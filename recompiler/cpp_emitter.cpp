#include "cpp_emitter.h"
#include <fstream>
#include <iostream>
#include <cassert>
#include <algorithm>
#include <cstring>
#include <map>

// ─────────────────────────────────────────────────────────────────────────────
// Helpers
// ─────────────────────────────────────────────────────────────────────────────
std::string CppEmitter::indent_str(int n) { return std::string(n * 4, ' '); }

static std::string escape_c_string(const std::string& s) {
    std::string res;
    res.reserve(s.size() * 2);
    for (unsigned char c : s) {
        if (c == '"') res += "\\\"";
        else if (c == '\\') res += "\\\\";
        else if (c == '\n') res += "\\n";
        else if (c == '\r') res += "\\r";
        else if (c == '\t') res += "\\t";
        else if (c < 32 || c >= 127) {
            char buf[8];
            // Octal escapes stop after 3 digits; \x would swallow following hex letters.
            snprintf(buf, sizeof(buf), "\\%03o", c);
            res += buf;
        } else {
            res += (char)c;
        }
    }
    return res;
}

std::string CppEmitter::cpp_type(IRType t) {
    switch (t) {
        case IRType::Void:   return "void";
        case IRType::Int:    return "jint";
        case IRType::Long:   return "jlong";
        case IRType::Float:  return "jfloat";
        case IRType::Double: return "jdouble";
        case IRType::Ref:    return "jref";
        case IRType::Byte:   return "jbyte";
        case IRType::Short:  return "jshort";
        case IRType::Char:   return "jchar";
        default:             return "jint";
    }
}

std::string CppEmitter::cpp_type_from_desc(char d) {
    switch (d) {
        case 'V': return "void";
        case 'Z': case 'B': case 'C': case 'S': case 'I': return "jint";
        case 'J': return "jlong";
        case 'F': return "jfloat";
        case 'D': return "jdouble";
        case 'L': case '[': return "jref";
        default:  return "jint";
    }
}

std::string CppEmitter::return_type_from_desc(const std::string& desc) {
    auto p = desc.find(')');
    if (p == std::string::npos || p + 1 >= desc.size()) return "void";
    return cpp_type_from_desc(desc[p + 1]);
}

// Build C++ parameter list from descriptor, e.g. "(ILjava/lang/String;)V"
std::string CppEmitter::params_from_desc(const std::string& desc,
                                          bool is_static,
                                          const std::string& class_name) {
    std::string result;
    if (!is_static) result += "jref p_this";

    if (desc.empty() || desc[0] != '(') return result;

    size_t i = 1;
    int pn = 0;
    while (i < desc.size() && desc[i] != ')') {
        if (!result.empty()) result += ", ";
        char c = desc[i];
        std::string t;
        if (c == 'L') {
            t = "jref";
            ++i;
            while (i < desc.size() && desc[i] != ';') ++i;
            if (i < desc.size()) ++i; // skip ';'
        } else if (c == '[') {
            t = "jref";
            while (i < desc.size() && desc[i] == '[') ++i;
            if (i < desc.size() && desc[i] == 'L') {
                while (i < desc.size() && desc[i] != ';') ++i;
                if (i < desc.size()) ++i;
            } else if (i < desc.size()) {
                ++i;
            }
        } else if (c == 'J' || c == 'D') {
            t = (c == 'J') ? "jlong" : "jdouble";
            ++i;
        } else {
            t = cpp_type_from_desc(c);
            ++i;
        }
        result += t + " p" + std::to_string(pn++);
    }
    return result;
}

// ClassName + method + descriptor → safe C identifier
std::string CppEmitter::mangle(const std::string& cls,
                                const std::string& method,
                                const std::string& desc) {
    auto sanitize = [](const std::string& s) {
        std::string r;
        r.reserve(s.size());
        for (unsigned char c : s) {
            if (std::isalnum(c)) r += (char)c;
            else                 r += '_';
        }
        return r;
    };
    return sanitize(cls) + "__" + sanitize(method) + "__" + sanitize(desc);
}

std::string CppEmitter::invoke_sym(int64_t cp_idx, const std::string& hint) {
    if (!hint.empty() && hint != "ldc" && hint != "ldc_w" && hint != "ldc2_w")
        return hint;
    return "j2me_invoke_" + std::to_string(cp_idx);
}

// ─────────────────────────────────────────────────────────────────────────────
// Method signature
// ─────────────────────────────────────────────────────────────────────────────
void CppEmitter::emit_method_signature(std::ostream& out,
                                        const IRMethod& m,
                                        bool definition) {
    // Apply symbol override if present
    std::string sym = m.method_name.empty() ? "unknown" : m.method_name;
    if (!m.is_static) {
        // instance method: ClassName__methodName__descriptor
        sym = mangle(m.class_name, m.method_name, m.descriptor);
    } else {
        sym = mangle(m.class_name, m.method_name, m.descriptor);
    }

    std::string ret  = return_type_from_desc(m.descriptor);
    std::string pars = params_from_desc(m.descriptor, m.is_static, m.class_name);

    out << ret << " " << sym << "(" << pars << ")";
    if (!definition) out << ";";
    out << "\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// Single instruction → C++ statement
// ─────────────────────────────────────────────────────────────────────────────
static const char* cmp_op_str(int64_t cond, IRType t) {
    // For If: cond 0=eq,1=ne,2=lt,3=ge,4=gt,5=le
    // For Ref: 0=eq,1=ne
    switch (cond) {
        case 0: return "==";
        case 1: return "!=";
        case 2: return "<";
        case 3: return ">=";
        case 4: return ">";
        case 5: return "<=";
        default: return "!=";
    }
}

void CppEmitter::emit_instr(std::ostream& out, const IRInstr& ins,
                              const std::unordered_map<int,std::string>& vn,
                              int ind) {
    auto S = indent_str(ind);
    auto v = [&](int id) -> std::string {
        auto it = vn.find(id);
        return (it != vn.end()) ? it->second : val_name(id);
    };
    auto dst_assign = [&](IRType t) -> std::string {
        if (ins.dst < 0) return "";
        return v(ins.dst) + " = ";
    };

    switch (ins.op) {
    case IROp::Nop: break;

    case IROp::Const: {
        if (ins.dst < 0) break;
        if (ins.type == IRType::Float) {
            out << S << dst_assign(ins.type) << (float)ins.imm_d << "f;\n";
        } else if (ins.type == IRType::Double) {
            out << S << dst_assign(ins.type) << ins.imm_d << ";\n";
        } else if (ins.type == IRType::Long) {
            out << S << dst_assign(ins.type) << ins.imm_i << "LL;\n";
        } else if (ins.type == IRType::Ref) {
            if (ins.imm_i == 0) {
                out << S << dst_assign(ins.type) << "nullptr;\n";
            } else {
                out << S << dst_assign(ins.type)
                    << "j2me_string_literal(\"" << escape_c_string(ins.imm_s) << "\");\n";
            }
        } else {
            out << S << dst_assign(ins.type) << ins.imm_i << ";\n";
        }
        break;
    }

    case IROp::LoadLocal: {
        if (ins.dst < 0) break;
        std::string dst_name = v(ins.dst);
        if (!ins.srcs.empty() && ins.srcs[0] >= 0) {
            std::string src_name = v(ins.srcs[0]);
            if (dst_name != src_name) {
                if (ins.type == IRType::Ref) {
                    out << S << dst_name << " = (jref)" << src_name << ";\n";
                } else {
                    out << S << dst_name << " = (" << cpp_type(ins.type) << ")" << src_name << ";\n";
                }
            }
        } else {
            if (ins.type == IRType::Ref) {
                out << S << dst_name << " = (jref)local_" << ins.imm_i << ";\n";
            } else {
                out << S << dst_name << " = (" << cpp_type(ins.type) << ")local_" << ins.imm_i << ";\n";
            }
        }
        break;
    }
    case IROp::StoreLocal:
        if (!ins.srcs.empty())
            out << S << "local_" << ins.imm_i << " = (intptr_t)" << v(ins.srcs[0]) << ";\n";
        break;

    // ── Arithmetic ─────────────────────────────────────────────────────────
    case IROp::Add: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " + " << v(ins.srcs[1]) << ";\n"; break;
    case IROp::Sub: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " - " << v(ins.srcs[1]) << ";\n"; break;
    case IROp::Mul: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " * " << v(ins.srcs[1]) << ";\n"; break;
    case IROp::Div:
        out << S << dst_assign(ins.type);
        if (ins.type == IRType::Int || ins.type == IRType::Long)
            out << (ins.type == IRType::Long ? "j2me_ldiv(" : "j2me_idiv(") << v(ins.srcs[0]) << ", " << v(ins.srcs[1]) << ");\n";
        else
            out << v(ins.srcs[0]) << " / " << v(ins.srcs[1]) << ";\n";
        break;
    case IROp::Rem:
        out << S << dst_assign(ins.type);
        if (ins.type == IRType::Int || ins.type == IRType::Long)
            out << (ins.type == IRType::Long ? "j2me_lrem(" : "j2me_irem(") << v(ins.srcs[0]) << ", " << v(ins.srcs[1]) << ");\n";
        else
            out << "std::fmod(" << v(ins.srcs[0]) << ", " << v(ins.srcs[1]) << ");\n";
        break;
    case IROp::Neg: out << S << dst_assign(ins.type) << "-" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::Shl: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " << (" << v(ins.srcs[1]) << " & " << (ins.type==IRType::Long?63:31) << ");\n"; break;
    case IROp::Shr: out << S << dst_assign(ins.type) << "((" << cpp_type(ins.type) << ")" << v(ins.srcs[0]) << ") >> (" << v(ins.srcs[1]) << " & " << (ins.type==IRType::Long?63:31) << ");\n"; break;
    case IROp::Ushr:
        if (ins.type == IRType::Long)
            out << S << dst_assign(ins.type) << "(jlong)((uint64_t)" << v(ins.srcs[0]) << " >> (" << v(ins.srcs[1]) << " & 63));\n";
        else
            out << S << dst_assign(ins.type) << "(jint)((uint32_t)" << v(ins.srcs[0]) << " >> (" << v(ins.srcs[1]) << " & 31));\n";
        break;
    case IROp::And: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " & " << v(ins.srcs[1]) << ";\n"; break;
    case IROp::Or:  out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " | " << v(ins.srcs[1]) << ";\n"; break;
    case IROp::Xor: out << S << dst_assign(ins.type) << v(ins.srcs[0]) << " ^ " << v(ins.srcs[1]) << ";\n"; break;

    // ── Conversions ────────────────────────────────────────────────────────
    case IROp::I2L: out << S << dst_assign(IRType::Long)   << "(jlong)"   << v(ins.srcs[0]) << ";\n"; break;
    case IROp::I2F: out << S << dst_assign(IRType::Float)  << "(jfloat)"  << v(ins.srcs[0]) << ";\n"; break;
    case IROp::I2D: out << S << dst_assign(IRType::Double) << "(jdouble)" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::L2I: out << S << dst_assign(IRType::Int)    << "(jint)"    << v(ins.srcs[0]) << ";\n"; break;
    case IROp::L2F: out << S << dst_assign(IRType::Float)  << "(jfloat)"  << v(ins.srcs[0]) << ";\n"; break;
    case IROp::L2D: out << S << dst_assign(IRType::Double) << "(jdouble)" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::F2I: out << S << dst_assign(IRType::Int)    << "j2me_f2i(" << v(ins.srcs[0]) << ");\n"; break;
    case IROp::F2L: out << S << dst_assign(IRType::Long)   << "j2me_f2l(" << v(ins.srcs[0]) << ");\n"; break;
    case IROp::F2D: out << S << dst_assign(IRType::Double) << "(jdouble)" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::D2I: out << S << dst_assign(IRType::Int)    << "j2me_d2i(" << v(ins.srcs[0]) << ");\n"; break;
    case IROp::D2L: out << S << dst_assign(IRType::Long)   << "j2me_d2l(" << v(ins.srcs[0]) << ");\n"; break;
    case IROp::D2F: out << S << dst_assign(IRType::Float)  << "(jfloat)"  << v(ins.srcs[0]) << ";\n"; break;
    case IROp::I2B: out << S << dst_assign(IRType::Int) << "(jint)(jbyte)" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::I2C: out << S << dst_assign(IRType::Int) << "(jint)(jchar)" << v(ins.srcs[0]) << ";\n"; break;
    case IROp::I2S: out << S << dst_assign(IRType::Int) << "(jint)(jshort)" << v(ins.srcs[0]) << ";\n"; break;

    // ── Comparisons ────────────────────────────────────────────────────────
    case IROp::Cmp:
        out << S << dst_assign(IRType::Int)
            << "(" << v(ins.srcs[0]) << " > " << v(ins.srcs[1]) << " ? 1 : "
            << v(ins.srcs[0]) << " < " << v(ins.srcs[1]) << " ? -1 : 0);\n";
        break;
    case IROp::Cmpl: // NaN → -1
        out << S << dst_assign(IRType::Int)
            << "j2me_cmpl(" << v(ins.srcs[0]) << ", " << v(ins.srcs[1]) << ");\n";
        break;
    case IROp::Cmpg: // NaN → +1
        out << S << dst_assign(IRType::Int)
            << "j2me_cmpg(" << v(ins.srcs[0]) << ", " << v(ins.srcs[1]) << ");\n";
        break;

    // ── Array ops ──────────────────────────────────────────────────────────
    case IROp::NewArray: {
        const char* elem_t = "jint";
        switch (ins.imm_i) {
            case 4: elem_t = "jbyte"; break;   // T_BOOLEAN
            case 5: elem_t = "jchar"; break;   // T_CHAR
            case 6: elem_t = "jfloat"; break;  // T_FLOAT
            case 7: elem_t = "jdouble"; break; // T_DOUBLE
            case 8: elem_t = "jbyte"; break;   // T_BYTE
            case 9: elem_t = "jshort"; break;  // T_SHORT
            case 10: elem_t = "jint"; break;   // T_INT
            case 11: elem_t = "jlong"; break;  // T_LONG
            default: elem_t = "jint"; break;
        }
        out << S << dst_assign(IRType::Ref)
            << "(jref)j2me_new_array<" << elem_t << ">(" << v(ins.srcs[0]) << ");\n";
        break;
    }
    case IROp::ANewArray:
        out << S << dst_assign(IRType::Ref)
            << "(jref)j2me_new_array<jref>(" << v(ins.srcs[0]) << ");\n";
        break;
    case IROp::MultiANewArray:
        out << S << dst_assign(IRType::Ref) << "j2me_multi_anewarray_typed(\"" << escape_c_string(ins.imm_s) << "\", " << ins.imm_i;
        for (int s : ins.srcs) out << ", " << v(s);
        out << ");\n";
        break;
    case IROp::ArrayLoad:
        out << S << dst_assign(ins.type)
            << "((" << cpp_type(ins.type) << ")j2me_array_get((" << cpp_type(ins.type) << "*)(jref)" << v(ins.srcs[0])
            << ", (int)(intptr_t)(" << v(ins.srcs[1]) << ")));\n";
        break;
    case IROp::ArrayStore:
        out << S << "j2me_array_get((" << cpp_type(ins.type) << "*)(jref)" << v(ins.srcs[0])
            << ", (int)(intptr_t)(" << v(ins.srcs[1]) << ")) = (" << cpp_type(ins.type) << ")" << v(ins.srcs[2]) << ";\n";
        break;
    case IROp::ArrayLength:
        out << S << dst_assign(IRType::Int)
            << "j2me_array_length((jint*)" << v(ins.srcs[0]) << ");\n";
        break;

    // ── Object ops ─────────────────────────────────────────────────────────
    case IROp::New:
        out << S << dst_assign(IRType::Ref)
            << "j2me_new_object(\"" << ins.imm_s << "\");\n";
        break;
    case IROp::GetField:
        out << S << dst_assign(ins.type)
            << "j2me_get_field_" << cpp_type(ins.type) << "("
            << v(ins.srcs[0]) << ", \"" << ins.imm_s << "\");\n";
        break;
    case IROp::PutField:
        out << S << "j2me_put_field_" << cpp_type(ins.type) << "("
            << v(ins.srcs[0]) << ", \"" << ins.imm_s << "\", "
            << v(ins.srcs[1]) << ");\n";
        break;
    case IROp::GetStatic:
        out << S << dst_assign(ins.type)
            << "j2me_get_static_" << cpp_type(ins.type)
            << "(\"" << ins.imm_s << "\");\n";
        break;
    case IROp::PutStatic:
        out << S << "j2me_put_static_" << cpp_type(ins.type)
            << "(\"" << ins.imm_s << "\", " << v(ins.srcs[0]) << ");\n";
        break;
    case IROp::CheckCast:
        out << S << dst_assign(IRType::Ref)
            << "j2me_checkcast(" << v(ins.srcs[0])
            << ", \"" << ins.imm_s << "\");\n";
        break;
    case IROp::InstanceOf:
        out << S << dst_assign(IRType::Int)
            << "j2me_instanceof(" << v(ins.srcs[0])
            << ", \"" << ins.imm_s << "\");\n";
        break;
    case IROp::Throw:
        if (current_has_handlers_) out << S << "sjc_pc = " << ins.bc_off << ";\n";
        out << S << "j2me_throw(" << v(ins.srcs[0]) << ");\n";
        out << S << "goto sjc_unwind;\n";
        break;

    // ── Invokes ────────────────────────────────────────────────────────────
    case IROp::InvokeVirtual:
    case IROp::InvokeInterface:
    case IROp::InvokeSpecial:
    case IROp::InvokeStatic: {
        bool is_dyn = (ins.imm_s == "invokedynamic");
        std::string sym;
        if (is_dyn) {
            sym = "j2me_invoke_dynamic";
        } else if (!ins.imm_s.empty() && !ins.imm_s2.empty()) {
            auto sep = ins.imm_s.find("::");
            std::string cls_part  = (sep != std::string::npos) ? ins.imm_s.substr(0, sep) : ins.imm_s;
            std::string meth_part = (sep != std::string::npos) ? ins.imm_s.substr(sep+2)  : "unknown";
            sym = mangle(cls_part, meth_part, ins.imm_s2);
            if(ins.op==IROp::InvokeVirtual || ins.op==IROp::InvokeInterface) sym="/*sjc_virtual*/"+sym;
        } else {
            sym = (ins.op == IROp::InvokeVirtual || ins.op == IROp::InvokeInterface)
                  ? "j2me_invoke_virtual"
                  : "j2me_invoke_static";
        }

        if (current_has_handlers_) out << S << "sjc_pc = " << ins.bc_off << ";\n";
        if (ins.dst >= 0 && ins.type != IRType::Void) {
            if (ins.type == IRType::Ref) {
                out << S << dst_assign(ins.type) << "(jref)";
            } else {
                out << S << dst_assign(ins.type) << "(" << cpp_type(ins.type) << ")";
            }
        } else {
            out << S;
        }

        std::vector<std::string> param_types;
        if (!is_dyn && ins.op != IROp::InvokeStatic) {
            param_types.push_back("jref");
        }
        if (!ins.imm_s2.empty()) {
            size_t pi = 0;
            if (ins.imm_s2[pi] == '(') ++pi;
            while (pi < ins.imm_s2.size() && ins.imm_s2[pi] != ')') {
                char c = ins.imm_s2[pi];
                if (c == 'L') {
                    param_types.push_back("jref");
                    ++pi;
                    while (pi < ins.imm_s2.size() && ins.imm_s2[pi] != ';') ++pi;
                    if (pi < ins.imm_s2.size()) ++pi;
                } else if (c == '[') {
                    param_types.push_back("jref");
                    while (pi < ins.imm_s2.size() && ins.imm_s2[pi] == '[') ++pi;
                    if (pi < ins.imm_s2.size() && ins.imm_s2[pi] == 'L') {
                        while (pi < ins.imm_s2.size() && ins.imm_s2[pi] != ';') ++pi;
                        if (pi < ins.imm_s2.size()) ++pi;
                    } else if (pi < ins.imm_s2.size()) {
                        ++pi;
                    }
                } else if (c == 'J') {
                    param_types.push_back("jlong");
                    ++pi;
                } else if (c == 'F') {
                    param_types.push_back("jfloat");
                    ++pi;
                } else if (c == 'D') {
                    param_types.push_back("jdouble");
                    ++pi;
                } else {
                    param_types.push_back("jint");
                    ++pi;
                }
            }
        }

        out << sym << "(";
        if (is_dyn) out << ins.imm_i;
        for (size_t i = 0; i < ins.srcs.size(); ++i) {
            if (i > 0 || is_dyn) out << ", ";
            std::string ptype = (i < param_types.size()) ? param_types[i] : "";
            if (ptype == "jref") {
                out << "(jref)(intptr_t)(" << v(ins.srcs[i]) << ")";
            } else if (ptype == "jlong") {
                out << "(jlong)(" << v(ins.srcs[i]) << ")";
            } else if (ptype == "jfloat") {
                out << "(jfloat)(" << v(ins.srcs[i]) << ")";
            } else if (ptype == "jdouble") {
                out << "(jdouble)(" << v(ins.srcs[i]) << ")";
            } else if (ptype == "jint") {
                out << "(jint)(" << v(ins.srcs[i]) << ")";
            } else {
                out << v(ins.srcs[i]);
            }
        }
        out << ");\n";
        out << S << "if (*sjc_exc_p) goto sjc_unwind;\n";
        break;
    }

    // ── Control flow ───────────────────────────────────────────────────────
    case IROp::Goto:
        if (!ins.targets.empty())
            out << S << "goto " << block_label(ins.targets[0]) << ";\n";
        break;

    case IROp::If: {
        if (ins.targets.size() < 2) break;
        const char* op = cmp_op_str(ins.imm_i, ins.type);
        out << S << "if (" << v(ins.srcs[0]) << " " << op << " " << v(ins.srcs[1]) << ") "
            << "goto " << block_label(ins.targets[0]) << "; "
            << "else goto " << block_label(ins.targets[1]) << ";\n";
        break;
    }

    case IROp::TableSwitch: {
        if (ins.srcs.empty()) break;
        int64_t lo = ins.imm_i;
        out << S << "switch (" << v(ins.srcs[0]) << ") {\n";
        // targets[0] = default, targets[1..] = cases starting at lo
        for (int i = 1; i < (int)ins.targets.size(); ++i) {
            out << S << "    case " << (lo + i - 1) << ": goto "
                << block_label(ins.targets[i]) << ";\n";
        }
        out << S << "    default: goto " << block_label(ins.targets[0]) << ";\n";
        out << S << "}\n";
        break;
    }

    case IROp::LookupSwitch: {
        if (ins.srcs.empty()) break;
        out << S << "switch (" << v(ins.srcs[0]) << ") {\n";
        // Parse imm_s: "match:target_offset;" pairs
        std::string pairs = ins.imm_s;
        size_t pos = 0;
        while (pos < pairs.size()) {
            auto semi = pairs.find(';', pos);
            if (semi == std::string::npos) break;
            auto colon = pairs.find(':', pos);
            if (colon == std::string::npos || colon > semi) { pos = semi+1; continue; }
            std::string match = pairs.substr(pos, colon - pos);
            std::string tgt   = pairs.substr(colon+1, semi - colon - 1);
            out << S << "    case " << match << ": goto bb_" << tgt << ";\n";
            pos = semi + 1;
        }
        out << S << "    default: goto " << block_label(ins.targets[0]) << ";\n";
        out << S << "}\n";
        break;
    }

    case IROp::Return: {
        std::string ret_t = return_type_from_desc(current_method_desc_);
        if (ret_t == "void") {
            out << S << "return;\n";
        } else if (ret_t == "jref") {
            out << S << "return nullptr;\n";
        } else if (ret_t == "jfloat") {
            out << S << "return 0.0f;\n";
        } else if (ret_t == "jdouble") {
            out << S << "return 0.0;\n";
        } else {
            out << S << "return 0;\n";
        }
        break;
    }
    case IROp::ReturnValue: {
        std::string ret_t = return_type_from_desc(current_method_desc_);
        if (!ins.srcs.empty() && ins.srcs[0] >= 0) {
            out << S << "return (" << ret_t << ")" << v(ins.srcs[0]) << ";\n";
        } else {
            if (ret_t == "void") out << S << "return;\n";
            else if (ret_t == "jref") out << S << "return nullptr;\n";
            else if (ret_t == "jfloat") out << S << "return 0.0f;\n";
            else if (ret_t == "jdouble") out << S << "return 0.0;\n";
            else out << S << "return 0;\n";
        }
        break;
    }

    case IROp::MonitorEnter:
    case IROp::MonitorExit:
        out << S << "/* monitor " << (ins.op==IROp::MonitorEnter?"enter":"exit")
            << " — stub */\n";
        break;

    default:
        out << S << "/* unhandled op " << (int)ins.op << " */\n";
        break;
    }
}

// ─────────────────────────────────────────────────────────────────────────────
// Emit one basic block: label, phi assignments, instructions
// ─────────────────────────────────────────────────────────────────────────────
void CppEmitter::emit_block(std::ostream& out, const IRMethod& m,
                             const CFG& cfg, const BasicBlock& bb,
                             const std::unordered_map<int,std::string>& vn) {
    out << "    " << block_label(bb.bc_start) << ":;\n";

    // Emit phi assignments (declared at function top, assigned here)
    for (auto& [var, phi_dst] : bb.phi_dsts) {
        // phi_dst = phi(pred0:v_x, pred1:v_y, ...)
        // Emitted as: phi_N = chosen_src (filled from phi_srcs)
        auto it = bb.phi_srcs.find(phi_dst);
        if (it == bb.phi_srcs.end() || it->second.empty()) continue;
        // Emit as a chain of conditional assignments — simplified to first src
        // A full emitter would emit the phi as a pre-header mux; here we
        // use a __builtin approach via a declared variable + assignments in preds.
        // We already handle this by emitting "phi_N = src" at the end of each pred block.
        // So here we just note the variable exists.
        (void)phi_dst;
    }

    // Emit instructions
    for (int idx : bb.instr_indices) {
        const IRInstr& ins = m.instrs[idx];
        // Skip control-flow terminators here — handled separately below
        if (ins.op == IROp::Goto || ins.op == IROp::If ||
            ins.op == IROp::Return || ins.op == IROp::ReturnValue ||
            ins.op == IROp::TableSwitch || ins.op == IROp::LookupSwitch ||
            ins.op == IROp::Throw)
        {
            // Emit phi src assignments to successors before the jump
            for (int succ_id : bb.succs) {
                const BasicBlock& succ = cfg.block(succ_id);
                for (auto& [var, phi_dst] : succ.phi_dsts) {
                    auto sit = succ.phi_srcs.find(phi_dst);
                    if (sit == succ.phi_srcs.end()) continue;
                    for (auto& [pred_id, src_val] : sit->second) {
                        if (pred_id == bb.id) {
                            if (src_val >= 0) {
                                auto vit = vn.find(src_val);
                                std::string src_name = (vit != vn.end()) ? vit->second : val_name(src_val);
                                out << "    phi_" << phi_dst << " = (intptr_t)" << src_name << ";\n";
                            } else {
                                out << "    phi_" << phi_dst << " = local_" << var << ";\n";
                            }
                        }
                    }
                }
            }
            emit_instr(out, ins, vn, 1);
        } else {
            emit_instr(out, ins, vn, 1);
        }
    }

    // If block has no explicit terminator, fall through to next block
    if (!bb.succs.empty() && !bb.instr_indices.empty()) {
        const IRInstr& last = m.instrs[bb.instr_indices.back()];
        bool has_term = (last.op == IROp::Goto || last.op == IROp::If ||
                         last.op == IROp::Return || last.op == IROp::ReturnValue ||
                         last.op == IROp::TableSwitch || last.op == IROp::LookupSwitch ||
                         last.op == IROp::Throw);
        if (!has_term)
            out << "    goto " << block_label(cfg.block(bb.succs[0]).bc_start) << ";\n";
    }
    out << "\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// Emit a complete method
// ─────────────────────────────────────────────────────────────────────────────
void CppEmitter::emit_method(std::ostream& out, const IRMethod& m) {
    // Work on a mutable copy — CFGBuilder and SSABuilder modify it
    IRMethod mm = m;
    current_method_desc_ = mm.descriptor;
    current_has_handlers_ = !mm.exceptions.empty() && mm.stk_local_base >= 0;

    std::cerr << "    [emit_method] " << m.method_name
              << " instrs=" << m.instrs.size() << "\n";


    // Build CFG
    CFGBuilder cfg_builder;
    CFG cfg;
    try {
        cfg = cfg_builder.build(mm);
    } catch (...) {
        out << "// [CFG build failed for " << m.method_name << "]\n";
        emit_method_signature(out, m, true);
        out << "{ return; }\n\n";
        return;
    }


    // SSA renaming
    try {
        SSABuilder ssa;
        ssa.rename(cfg, mm);
    } catch (...) {
        // SSA failure is non-fatal — emit without SSA
    }


    // Build value name map
    std::unordered_map<int,std::string> vn;
    for (auto& ins : mm.instrs)
        if (ins.dst >= 0) vn[ins.dst] = val_name(ins.dst);
    for (auto& bb : cfg.blocks)
        for (auto& [var, phi_dst] : bb.phi_dsts)
            vn[phi_dst] = "phi_" + std::to_string(phi_dst);


    // Signature
    try {
        emit_method_signature(out, mm, true);
    } catch (...) {
        out << "void " << mangle(mm.class_name, mm.method_name, mm.descriptor) << "_stub() {}\n\n";
        std::cerr << "      [signature crash — stub emitted]\n";
        return;
    }
    out << "{\n";


    // Declare locals. JVM local slots: long/double parameters occupy two slots, so the
    // parameter after a long lives at slot+2, not slot+1.
    std::map<int, std::string> param_at;
    {
        int slot = 0, index = 0;
        if (!mm.is_static) param_at[slot++] = "p_this";
        const std::string& d = mm.descriptor;
        for (size_t i = 1; i < d.size() && d[i] != ')'; ++index) {
            char c = d[i];
            param_at[slot] = "p" + std::to_string(index);
            if (c == 'J' || c == 'D') { slot += 2; ++i; continue; }
            ++slot;
            if (c == 'L') { i = d.find(';', i) + 1; continue; }
            if (c == '[') {
                while (i < d.size() && d[i] == '[') ++i;
                if (i < d.size() && d[i] == 'L') i = d.find(';', i);
                ++i; continue;
            }
            ++i;
        }
    }
    for (int i = 0; i < mm.num_locals; ++i) {
        auto found = param_at.find(i);
        std::string init = found != param_at.end() ? found->second : "0";
        out << "    intptr_t local_" << i << " = (intptr_t)" << init
            << ";\n";
    }

    // A back edge can target the first bytecode. On entry from the caller,
    // the merge sees the initial JVM locals, including parameters.
    for (const auto& bb : cfg.blocks) {
        for (const auto& [var, phi_dst] : bb.phi_dsts) {
            out << "    intptr_t phi_" << phi_dst << " = ";
            if (bb.id == cfg.entry && var >= 0 && var < mm.num_locals)
                out << "local_" << var;
            else
                out << "0";
            out << ";\n";
        }
    }

    // Declare all SSA / temporary values at top to avoid jump over initialization
    std::unordered_map<int, IRType> val_types;
    for (size_t i = 0; i < mm.val_types.size(); ++i) {
        val_types[(int)i] = mm.val_types[i];
    }
    for (const auto& ins : mm.instrs) {
        if (ins.dst >= 0) {
            val_types[ins.dst] = ins.type;
        }
        for (int s : ins.srcs) {
            if (s >= 0 && val_types.find(s) == val_types.end()) {
                val_types[s] = IRType::Int;
            }
        }
    }
    for (const auto& bb : cfg.blocks) {
        for (const auto& [dst, srcs] : bb.phi_srcs) {
            for (const auto& [pred, sv] : srcs) {
                if (sv >= 0 && val_types.find(sv) == val_types.end()) {
                    val_types[sv] = IRType::Int;
                }
            }
        }
    }
    for (const auto& [id, t] : val_types) {
        auto it = vn.find(id);
        std::string name = (it != vn.end()) ? it->second : val_name(id);
        if (name == "p_this") continue;
        if (name.size() >= 2 && name[0] == 'p' && std::isdigit(name[1])) continue;
        if (name.rfind("phi_", 0) == 0) continue;

        if (t == IRType::Ref) {
            out << "    jref " << name << " = nullptr;\n";
        } else if (t == IRType::Long) {
            out << "    jlong " << name << " = 0;\n";
        } else if (t == IRType::Float) {
            out << "    jfloat " << name << " = 0.0f;\n";
        } else if (t == IRType::Double) {
            out << "    jdouble " << name << " = 0.0;\n";
        } else {
            out << "    jint " << name << " = 0;\n";
        }
    }

    out << "    intptr_t v_dummy = 0;\n";
    out << "    jref* sjc_exc_p = sjc_pending_slot();\n";
    if (current_has_handlers_) out << "    int sjc_pc = -1;\n";
    out << "\n";

    // Emit blocks in RPO
    for (int bid : cfg.rpo) {
        if (bid < 0 || bid >= cfg.num_blocks()) continue;
        const BasicBlock& bb = cfg.block(bid);

        std::cerr << "        [block] " << bid
                  << " instrs=" << bb.instr_indices.size() << "\n";

        out << "    " << block_label(bb.bc_start) << ":;\n";

        for (int idx : bb.instr_indices) {
            // Bounds check — critical
            if (idx < 0 || idx >= (int)mm.instrs.size()) continue;
            const IRInstr& ins = mm.instrs[idx];

            std::cerr << "          [ins] op=" << (int)ins.op
                      << " dst=" << ins.dst
                      << " srcs=" << ins.srcs.size() << "\n";

            bool is_term = (ins.op == IROp::Goto   || ins.op == IROp::If     ||
                            ins.op == IROp::Return  || ins.op == IROp::ReturnValue ||
                            ins.op == IROp::TableSwitch || ins.op == IROp::LookupSwitch ||
                            ins.op == IROp::Throw);

            if (is_term) {
                // Emit phi-src assignments before jump
                for (int succ_id : bb.succs) {
                    if (succ_id < 0 || succ_id >= cfg.num_blocks()) continue;
                    const BasicBlock& succ = cfg.block(succ_id);
                    for (auto& [var, phi_dst] : succ.phi_dsts) {
                        auto sit = succ.phi_srcs.find(phi_dst);
                        if (sit == succ.phi_srcs.end()) continue;
                        for (auto& [pred_id, src_val] : sit->second) {
                            if (pred_id == bb.id) {
                                if (src_val >= 0) {
                                    auto vit = vn.find(src_val);
                                    std::string sn = (vit != vn.end()) ? vit->second : val_name(src_val);
                                    out << "    phi_" << phi_dst << " = (intptr_t)" << sn << ";\n";
                                } else {
                                    out << "    phi_" << phi_dst << " = local_" << var << ";\n";
                                }
                            }
                        }
                    }
                }
            }
            emit_instr(out, ins, vn, 1);
        }

        // Fall-through if no explicit terminator
        if (!bb.succs.empty() && !bb.instr_indices.empty()) {
            int last_idx = bb.instr_indices.back();
            if (last_idx >= 0 && last_idx < (int)mm.instrs.size()) {
                const IRInstr& last = mm.instrs[last_idx];
                bool has_term = (last.op == IROp::Goto   || last.op == IROp::If     ||
                                 last.op == IROp::Return  || last.op == IROp::ReturnValue ||
                                 last.op == IROp::TableSwitch || last.op == IROp::LookupSwitch ||
                                 last.op == IROp::Throw);
                if (!has_term && bb.succs[0] >= 0 && bb.succs[0] < cfg.num_blocks()) {
                    int succ_id = bb.succs[0];
                    const BasicBlock& succ = cfg.block(succ_id);
                    for (auto& [var, phi_dst] : succ.phi_dsts) {
                        auto sit = succ.phi_srcs.find(phi_dst);
                        if (sit == succ.phi_srcs.end()) continue;
                        for (auto& [pred_id, src_val] : sit->second) {
                            if (pred_id == bb.id) {
                                if (src_val >= 0) {
                                    auto vit = vn.find(src_val);
                                    std::string sn = (vit != vn.end()) ? vit->second : val_name(src_val);
                                    out << "    phi_" << phi_dst << " = (intptr_t)" << sn << ";\n";
                                } else {
                                    out << "    phi_" << phi_dst << " = local_" << var << ";\n";
                                }
                            }
                        }
                    }
                    out << "    goto " << block_label(cfg.block(bb.succs[0]).bc_start) << ";\n";
                }
            }
        }
        out << "\n";
    }

    // Exception dispatch. A call or athrow left *sjc_exc_p set: find the first matching
    // table entry for the throwing bytecode offset, hand the exception to its handler on
    // the spilled operand stack, and re-seed the handler's phis from the always-current
    // locals (the throw happened mid-block, so predecessor-end phi copies are stale).
    out << "    sjc_unwind:;\n";
    if (current_has_handlers_) {
        for (size_t e = 0; e < mm.exceptions.size(); ++e) {
            const auto& ex = mm.exceptions[e];
            const std::string type = e < mm.exception_types.size() ? mm.exception_types[e] : std::string();
            out << "    if (sjc_pc >= " << ex.start_pc << " && sjc_pc < " << ex.end_pc
                << " && sjc_exc_matches(*sjc_exc_p, \"" << escape_c_string(type) << "\")) {\n";
            out << "        local_" << mm.stk_local_base << " = (intptr_t)*sjc_exc_p;\n";
            out << "        *sjc_exc_p = nullptr;\n";
            for (const auto& bb : cfg.blocks) {
                if (bb.bc_start != ex.handler_pc) continue;
                for (auto& [var, phi_dst] : bb.phi_dsts)
                    out << "        phi_" << phi_dst << " = local_" << var << ";\n";
            }
            out << "        goto " << block_label(ex.handler_pc) << ";\n";
            out << "    }\n";
        }
    }
    {
        std::string ret_t = return_type_from_desc(current_method_desc_);
        if (ret_t == "void") out << "    return;\n";
        else if (ret_t == "jref") out << "    return nullptr;\n";
        else if (ret_t == "jfloat") out << "    return 0.0f;\n";
        else if (ret_t == "jdouble") out << "    return 0.0;\n";
        else out << "    return 0;\n";
    }

    out << "}\n\n";
}

// ─────────────────────────────────────────────────────────────────────────────
// Public: emit one class file
// ─────────────────────────────────────────────────────────────────────────────
bool CppEmitter::emit(const std::string& out_path) {
    std::ofstream f(out_path);
    if (!f) {
        std::cerr << "[emitter] Cannot open: " << out_path << "\n";
        return false;
    }

    // File header
    f << "// Auto-generated by j2me-recomp — DO NOT EDIT\n";
    f << "#include \"j2me_runtime.h\"\n";
    f << "#include \"j2me_glue.h\"\n";
    f << "#include <cmath>\n\n";

    // Forward declarations
    f << "// Forward declarations\n";
    for (auto& m : methods_) {
        emit_method_signature(f, m, /*definition=*/false);
    }
    f << "\n";

    // Method bodies
    for (auto& m : methods_) {
        f << "// method: " << m.method_name << "\n";
        f.flush();
        emit_method(f, m);
    }

    return true;
}

// ─────────────────────────────────────────────────────────────────────────────
// Static: emit shared glue header (vtable dispatch + ldc table stubs)
// ─────────────────────────────────────────────────────────────────────────────
bool CppEmitter::emit_glue(const std::string& out_dir,
                             const std::vector<ClassFile>& classes,
                             const TomlConfig& cfg) {
    // ── j2me_glue.h ──────────────────────────────────────────────────────────
    {
        std::ofstream h(out_dir + "/j2me_glue.h");
        if (!h) return false;

        h << "// Auto-generated by j2me-recomp — DO NOT EDIT\n";
        h << "#pragma once\n";
        h << "#include \"j2me_runtime.h\"\n";
        h << "#include \"j2me_stubs.h\"\n\n";

        // Integer arithmetic helpers (Java semantics)
        h << R"(
#include <cmath>
#include <cstdint>
#include <climits>

// ── Arithmetic helpers ────────────────────────────────────────────────────────
inline jint  j2me_idiv(jint  a, jint  b) { return b ? a/b : 0; }
inline jlong j2me_ldiv(jlong a, jlong b) { return b ? a/b : 0LL; }
inline jint  j2me_irem(jint  a, jint  b) { return b ? a%b : 0; }
inline jlong j2me_lrem(jlong a, jlong b) { return b ? a%b : 0LL; }
inline jint  j2me_f2i(jfloat  v) { if (std::isnan(v)) return 0; if (v>=(float)INT32_MAX) return INT32_MAX; if (v<=(float)INT32_MIN) return INT32_MIN; return (jint)v; }
inline jlong j2me_f2l(jfloat  v) { if (std::isnan(v)) return 0; if (v>=9.2e18f) return INT64_MAX; if (v<=-9.2e18f) return INT64_MIN; return (jlong)v; }
inline jint  j2me_d2i(jdouble v) { if (std::isnan(v)) return 0; if (v>=(double)INT32_MAX) return INT32_MAX; if (v<=(double)INT32_MIN) return INT32_MIN; return (jint)v; }
inline jlong j2me_d2l(jdouble v) { if (std::isnan(v)) return 0; if (v>=9.2e18) return INT64_MAX; if (v<=-9.2e18) return INT64_MIN; return (jlong)v; }
inline jint j2me_cmpl(jfloat  a, jfloat  b) { if (std::isnan(a)||std::isnan(b)) return -1; return (a>b)?1:(a<b)?-1:0; }
inline jint j2me_cmpg(jfloat  a, jfloat  b) { if (std::isnan(a)||std::isnan(b)) return  1; return (a>b)?1:(a<b)?-1:0; }
inline jint j2me_cmpl(jdouble a, jdouble b) { if (std::isnan(a)||std::isnan(b)) return -1; return (a>b)?1:(a<b)?-1:0; }
inline jint j2me_cmpg(jdouble a, jdouble b) { if (std::isnan(a)||std::isnan(b)) return  1; return (a>b)?1:(a<b)?-1:0; }

// String literal — returns a stable jref for a C string constant
// The host may localize literals (English text, PC key names); glue.cpp has a pass-through default.
jref sjc_translate_literal(const char* s);
inline jref j2me_string_literal(const char* s) { return sjc_translate_literal(s); }

// ── Object / array helpers ────────────────────────────────────────────────────
jref   j2me_new_object(const char* class_name);
jref   j2me_checkcast (jref obj, const char* class_name);
jint   j2me_instanceof(jref obj, const char* class_name);
void   j2me_throw     (jref exc);
// Java exceptions: a per-thread pending exception, checked after every call.
jref*  sjc_pending_slot();
jref   sjc_take_pending();
void   sjc_raise(const char* exc_class);
jint   sjc_exc_matches(jref exc, const char* type);
jref   j2me_multi_anewarray(int dims, ...);
jref   j2me_multi_anewarray_typed(const char* descriptor,int allocated,...);

// ── Field access — typed, string-keyed ────────────────────────────────────────
jint    j2me_get_field_jint   (jref obj, const char* key);
jlong   j2me_get_field_jlong  (jref obj, const char* key);
jfloat  j2me_get_field_jfloat (jref obj, const char* key);
jdouble j2me_get_field_jdouble(jref obj, const char* key);
jref    j2me_get_field_jref   (jref obj, const char* key);
void    j2me_put_field_jint   (jref obj, const char* key, jint    val);
void    j2me_put_field_jlong  (jref obj, const char* key, jlong   val);
void    j2me_put_field_jfloat (jref obj, const char* key, jfloat  val);
void    j2me_put_field_jdouble(jref obj, const char* key, jdouble val);
void    j2me_put_field_jref   (jref obj, const char* key, jref    val);

jint    j2me_get_static_jint   (const char* key);
jlong   j2me_get_static_jlong  (const char* key);
jfloat  j2me_get_static_jfloat (const char* key);
jdouble j2me_get_static_jdouble(const char* key);
jref    j2me_get_static_jref   (const char* key);
void    j2me_put_static_jint   (const char* key, jint    val);
void    j2me_put_static_jlong  (const char* key, jlong   val);
void    j2me_put_static_jfloat (const char* key, jfloat  val);
void    j2me_put_static_jdouble(const char* key, jdouble val);
void    j2me_put_static_jref   (const char* key, jref    val);

// ── Virtual dispatch fallback ─────────────────────────────────────────────────
jint j2me_invoke_virtual(const char* sym, ...);
jint j2me_invoke_static (const char* sym, ...);
jint j2me_invoke_dynamic(jint cp_idx, ...);
)";
        h << "\n";

        // ── Forward declarations for all methods across all classes ───────────
        h << "// ── Method forward declarations for all classes ──────────────────\n";
        for (const auto& cls : classes) {
            h << "// Class " << cls.name << "\n";
            h << "// SJC_CLASS " << cls.name << " " << cls.super_name;
            for(const auto& interface:cls.interfaces)h << " " << interface;
            h << "\n";
            for(const auto& field:cls.fields)h << "// SJC_FIELD " << cls.name << " " << field.name << " " << field.descriptor << "\n";
            for (const auto& mi : cls.methods) {
                std::string sym = mangle(cls.name, mi.name, mi.descriptor);
                std::string ret = return_type_from_desc(mi.descriptor);
                bool is_static = mi.is_static;
                std::string pars = params_from_desc(mi.descriptor, is_static, cls.name);
                h << "// SJC_METHOD " << cls.name << " " << mi.name << " " << mi.descriptor << " " << (is_static?1:0) << "\n";
                h << ret << " " << sym << "(" << pars << ");\n";
            }
        }
        h << "\n";
    }

    // ── j2me_glue.cpp ─────────────────────────────────────────────────────────
    {
        std::ofstream c(out_dir + "/j2me_glue.cpp");
        if (!c) return false;

        c << "// Auto-generated by j2me-recomp — DO NOT EDIT\n";
        c << "#include \"j2me_glue.h\"\n";
        c << "#include <cstring>\n";
        c << "#include <cstdarg>\n";
        c << "#include <cstdio>\n";
        c << "#include <unordered_map>\n";
        c << "#include <string>\n";
        c << "#include <mutex>\n#include <atomic>\n#include <map>\n\n";

        c << R"(
static J2MEObject* obj_cast(jref r) { return static_cast<J2MEObject*>(r); }

jref j2me_new_object(const char* class_name) {
    auto* o = new J2MEObject();
    o->class_name = class_name;
    return o;
}
jref j2me_checkcast(jref obj, const char* class_name) {
    (void)class_name;
    return obj;
}
jint j2me_instanceof(jref obj, const char* class_name) {
    if (!obj) return 0;
    (void)class_name;
    return 1;
}
__attribute__((weak)) jref sjc_translate_literal(const char* s) { return (jref)(uintptr_t)s; }
static thread_local jref sjc_pending = nullptr;
jref* sjc_pending_slot() { return &sjc_pending; }
jref sjc_take_pending() { jref e = sjc_pending; sjc_pending = nullptr; return e; }
void j2me_throw(jref exc) {
    if (!exc) exc = j2me_new_object("java/lang/NullPointerException");
    sjc_pending = exc;
}
// Runtime stubs report failures by short name ("EOFException"); give them the Java class.
void sjc_raise(const char* exc_class) {
    static const char* const known[][2] = {
        {"IOException","java/io/IOException"}, {"EOFException","java/io/EOFException"},
        {"RecordStoreException","javax/microedition/rms/RecordStoreException"},
        {"RecordStoreNotFoundException","javax/microedition/rms/RecordStoreNotFoundException"},
        {"InvalidRecordIDException","javax/microedition/rms/InvalidRecordIDException"},
        {"MediaException","javax/microedition/media/MediaException"},
    };
    const char* name = exc_class ? exc_class : "java/lang/RuntimeException";
    if (!std::strchr(name, '/')) {
        static thread_local std::string full;
        full = std::string("java/lang/") + name;
        for (auto& k : known) if (std::strcmp(k[0], name) == 0) full = k[1];
        name = full.c_str();
        static std::mutex m; static std::unordered_map<std::string, const char*> interned;
        std::lock_guard<std::mutex> l(m);
        auto it = interned.find(full);
        if (it == interned.end()) it = interned.emplace(full, (new std::string(full))->c_str()).first;
        name = it->second;
    }
    sjc_pending = j2me_new_object(name);
}
static const char* sjc_builtin_parent(const char* c) {
    static const char* const parents[][2] = {
        {"java/io/EOFException","java/io/IOException"}, {"java/io/IOException","java/lang/Exception"},
        {"java/io/UnsupportedEncodingException","java/io/IOException"},
        {"java/lang/RuntimeException","java/lang/Exception"}, {"java/lang/Exception","java/lang/Throwable"},
        {"java/lang/Error","java/lang/Throwable"}, {"java/lang/OutOfMemoryError","java/lang/Error"},
        {"java/lang/InterruptedException","java/lang/Exception"},
        {"java/lang/ClassNotFoundException","java/lang/Exception"},
        {"java/lang/IllegalArgumentException","java/lang/RuntimeException"},
        {"java/lang/NumberFormatException","java/lang/IllegalArgumentException"},
        {"java/lang/IllegalStateException","java/lang/RuntimeException"},
        {"java/lang/ArithmeticException","java/lang/RuntimeException"},
        {"java/lang/NullPointerException","java/lang/RuntimeException"},
        {"java/lang/ClassCastException","java/lang/RuntimeException"},
        {"java/lang/NegativeArraySizeException","java/lang/RuntimeException"},
        {"java/lang/IndexOutOfBoundsException","java/lang/RuntimeException"},
        {"java/lang/ArrayIndexOutOfBoundsException","java/lang/IndexOutOfBoundsException"},
        {"java/lang/StringIndexOutOfBoundsException","java/lang/IndexOutOfBoundsException"},
        {"javax/microedition/rms/RecordStoreException","java/lang/Exception"},
        {"javax/microedition/rms/RecordStoreNotFoundException","javax/microedition/rms/RecordStoreException"},
        {"javax/microedition/rms/InvalidRecordIDException","javax/microedition/rms/RecordStoreException"},
        {"javax/microedition/rms/RecordStoreFullException","javax/microedition/rms/RecordStoreException"},
        {"javax/microedition/rms/RecordStoreNotOpenException","javax/microedition/rms/RecordStoreException"},
        {"javax/microedition/media/MediaException","java/lang/Exception"},
    };
    for (auto& p : parents) if (std::strcmp(p[0], c) == 0) return p[1];
    return nullptr;
}
jint sjc_exc_matches(jref exc, const char* type) {
    if (!type || !*type) return 1;                       // catch-all / finally
    if (std::strcmp(type, "java/lang/Throwable") == 0) return 1;
    if (j2me_instanceof(exc, type)) return 1;             // game-defined hierarchy
    const char* c = exc ? obj_cast(exc)->class_name : nullptr;
    for (int depth = 0; c && depth < 16; ++depth) {
        if (std::strcmp(c, type) == 0) return 1;
        c = sjc_builtin_parent(c);
    }
    // A game exception class extends some Java exception; Exception catches all but Errors.
    if (std::strcmp(type, "java/lang/Exception") == 0) {
        const char* n = exc ? obj_cast(exc)->class_name : nullptr;
        return !(n && std::strstr(n, "Error"));
    }
    return 0;
}
jref j2me_multi_anewarray(int dims, ...) {
    (void)dims; return j2me_new_array<jref>(dims);
}

static jref sjc_new_array_level(const char* desc,int full,int allocated,const int* sizes,int level) {
    int length=sizes[level];
    if(level==full-1) {
        switch(desc[full]) {
            case 'B':case 'Z':return (jref)j2me_new_array<jbyte>(length);
            case 'S':return (jref)j2me_new_array<jshort>(length);
            case 'C':return (jref)j2me_new_array<jchar>(length);
            case 'J':return (jref)j2me_new_array<jlong>(length);
            case 'F':return (jref)j2me_new_array<jfloat>(length);
            case 'D':return (jref)j2me_new_array<jdouble>(length);
            case 'I':return (jref)j2me_new_array<jint>(length);
            default:return (jref)j2me_new_array<jref>(length);
        }
    }
    auto* result=j2me_new_array<jref>(length);
    if(level+1<allocated)for(int i=0;i<length;i++)result[i]=sjc_new_array_level(desc,full,allocated,sizes,level+1);
    return (jref)result;
}
jref j2me_multi_anewarray_typed(const char* desc,int allocated,...) {
    int full=0;while(desc && desc[full]=='[')++full;
    if(!desc || allocated<1 || allocated>full || allocated>255)return nullptr;
    std::vector<int> sizes(allocated);
    va_list args;va_start(args,allocated);
    bool valid=true;
    for(int i=0;i<allocated;i++){sizes[i]=va_arg(args,int);if(sizes[i]<0)valid=false;}
    va_end(args);
    if(!valid){j2me_throw_stub("NegativeArraySizeException","multianewarray");return nullptr;}
    return sjc_new_array_level(desc,full,allocated,sizes.data(),0);
}

// ── Field helpers (instance) ──────────────────────────────────────────────────
static std::mutex g_layout_lock;
static std::unordered_map<std::string, std::unordered_map<std::string, int>> g_layouts;
static int field_slot_slow(J2MEObject* o, const char* key) {
    if (!std::strchr(key, ':')) {
        auto it = o->field_map.find(key);
        if (it != o->field_map.end()) return it->second;
        int slot = J2MEObject::NSLOTS - 1 - (int)o->field_map.size();
        o->field_map[key] = slot;
        return slot;
    }
    std::lock_guard<std::mutex> l(g_layout_lock);
    auto& layout = g_layouts[o->class_name ? o->class_name : ""];
    auto it = layout.find(key);
    if (it != layout.end()) return it->second;
    int slot = (int)layout.size();
    if (slot >= J2MEObject::NSLOTS - 64) return 0;
    layout.emplace(key, slot);
    return slot;
}
// Lookup cache shared by both game threads: each entry is an immutable node published with
// one atomic pointer store (MinGW thread_local is emulated and costs a call per access).
struct SjcFieldNode { const char* cls; const char* key; int slot; };
static std::atomic<const SjcFieldNode*> g_field_cache[8192];
static int field_slot(jref obj, const char* key) {
    if (!obj) return 0;
    auto* o = obj_cast(obj);
    auto& cell = g_field_cache[(((uintptr_t)o->class_name >> 4) * 31 + ((uintptr_t)key >> 3)) & 8191];
    const SjcFieldNode* e = cell.load(std::memory_order_acquire);
    if (e && e->key == key && e->cls == o->class_name) return e->slot;
    int slot = field_slot_slow(o, key);
    if (std::strchr(key, ':')) {
        static std::mutex lock_;
        static std::map<std::pair<const char*, const char*>, SjcFieldNode*> nodes;
        std::lock_guard<std::mutex> l(lock_);
        auto& n = nodes[{o->class_name, key}];
        if (!n) n = new SjcFieldNode{o->class_name, key, slot};
        cell.store(n, std::memory_order_release);
    }
    return slot;
}

jint    j2me_get_field_jint   (jref o, const char* k) { if (!o) return 0; return obj_cast(o)->slots[field_slot(o,k)].i; }
jlong   j2me_get_field_jlong  (jref o, const char* k) { if (!o) return 0; return obj_cast(o)->slots[field_slot(o,k)].l; }
jfloat  j2me_get_field_jfloat (jref o, const char* k) { if (!o) return 0.0f; return obj_cast(o)->slots[field_slot(o,k)].f; }
jdouble j2me_get_field_jdouble(jref o, const char* k) { if (!o) return 0.0; return obj_cast(o)->slots[field_slot(o,k)].d; }
jref    j2me_get_field_jref   (jref o, const char* k) { if (!o) return nullptr; return obj_cast(o)->slots[field_slot(o,k)].r; }
void    j2me_put_field_jint   (jref o, const char* k, jint    v) { if (!o) return; obj_cast(o)->slots[field_slot(o,k)].i = v; }
void    j2me_put_field_jlong  (jref o, const char* k, jlong   v) { if (!o) return; obj_cast(o)->slots[field_slot(o,k)].l = v; }
void    j2me_put_field_jfloat (jref o, const char* k, jfloat  v) { if (!o) return; obj_cast(o)->slots[field_slot(o,k)].f = v; }
void    j2me_put_field_jdouble(jref o, const char* k, jdouble v) { if (!o) return; obj_cast(o)->slots[field_slot(o,k)].d = v; }
void    j2me_put_field_jref   (jref o, const char* k, jref    v) { if (!o) return; obj_cast(o)->slots[field_slot(o,k)].r = v; }

// ── Static fields ─────────────────────────────────────────────────────────────
static std::unordered_map<std::string, J2MEObject::Slot> g_statics;
static std::mutex g_statics_lock;
struct SjcStaticNode { const char* key; J2MEObject::Slot* slot; };
static std::atomic<const SjcStaticNode*> g_static_cache[4096];
static J2MEObject::Slot& static_slot(const char* k) {
    auto& cell = g_static_cache[((uintptr_t)k >> 3) & 4095];
    const SjcStaticNode* e = cell.load(std::memory_order_acquire);
    if (e && e->key == k) return *e->slot;
    std::lock_guard<std::mutex> l(g_statics_lock);
    static std::map<const char*, SjcStaticNode*> nodes;
    auto& n = nodes[k];
    if (!n) n = new SjcStaticNode{k, &g_statics[k]};
    cell.store(n, std::memory_order_release);
    return *n->slot;
}
void sjc_dump_statics(FILE* out) {
    std::lock_guard<std::mutex> l(g_statics_lock);
    for (auto& [k, v] : g_statics) if (k.size() > 2 && (k.back() == 'I' || k.back() == 'Z' || k.back() == 'B')) fprintf(out, "%s=%d%c", k.c_str(), v.i, 10);
}

jint    j2me_get_static_jint   (const char* k) { return static_slot(k).i; }
jlong   j2me_get_static_jlong  (const char* k) { return static_slot(k).l; }
jfloat  j2me_get_static_jfloat (const char* k) { return static_slot(k).f; }
jdouble j2me_get_static_jdouble(const char* k) { return static_slot(k).d; }
jref    j2me_get_static_jref   (const char* k) { return static_slot(k).r; }
void    j2me_put_static_jint   (const char* k, jint    v) { static_slot(k).i = v; }
void    j2me_put_static_jlong  (const char* k, jlong   v) { static_slot(k).l = v; }
void    j2me_put_static_jfloat (const char* k, jfloat  v) { static_slot(k).f = v; }
void    j2me_put_static_jdouble(const char* k, jdouble v) { static_slot(k).d = v; }
void    j2me_put_static_jref   (const char* k, jref    v) { static_slot(k).r = v; }

// ── Virtual dispatch fallback ─────────────────────────────────────────────────
jint j2me_invoke_virtual(const char* sym, ...) {
    std::fprintf(stderr, "[glue] Unresolved virtual: %s\n", sym ? sym : "?");
    return 0;
}
jint j2me_invoke_static(const char* sym, ...) {
    std::fprintf(stderr, "[glue] Unresolved static: %s\n", sym ? sym : "?");
    return 0;
}
jint j2me_invoke_dynamic(jint cp_idx, ...) {
    std::fprintf(stderr, "[glue] invokedynamic cp=%d\n", cp_idx);
    return 0;
}
)";
    }

    std::cout << "[emitter] Wrote j2me_glue.h + j2me_glue.cpp to " << out_dir << "\n";
    return true;
}
