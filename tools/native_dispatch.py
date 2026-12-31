"""Emit typed native virtual calls and canonical inherited-field keys from class metadata.

This remains static recompilation: each resolved method is an ordinary C++ call.
No bytecode interpreter or Java runtime is used by the resulting games.
"""
import re
from pathlib import Path

def mangle(owner,name,desc):
    clean=lambda s:re.sub('[^a-zA-Z0-9]','_',s)
    return clean(owner)+'__'+clean(name)+'__'+clean(desc)

def parameters(desc):
    result=[];i=1
    types={'V':'void','J':'jlong','F':'jfloat','D':'jdouble'}
    while desc[i]!=')':
        c=desc[i];i+=1
        if c=='L':i=desc.index(';',i)+1;result.append('jref')
        elif c=='[':
            while desc[i]=='[':i+=1
            if desc[i]=='L':i=desc.index(';',i)+1
            else:i+=1
            result.append('jref')
        else:result.append(types.get(c,'jint'))
    return types.get(desc[i+1],'jref' if desc[i+1] in 'L[' else 'jint'),result

def apply(folder):
    folder=Path(folder);header=folder/'j2me_glue.h';text=header.read_text(encoding='utf8')
    classes={};methods={};fields={}
    for line in text.splitlines():
        if line.startswith('// SJC_CLASS '):
            parts=line.split()[2:];classes[parts[0]]=parts[1:]
        elif line.startswith('// SJC_METHOD '):
            owner,name,desc,static=line.split()[2:];methods[(owner,name,desc)]=static=='1'
        elif line.startswith('// SJC_FIELD '):
            owner,name,desc=line.split()[2:];fields[(owner,name,desc)]=True
    if not classes:raise RuntimeError('Compiler class metadata missing')
    def ancestors(name,seen=None):
        seen=set() if seen is None else seen
        if name in seen:return []
        seen.add(name);result=[name]
        for parent in classes.get(name,[]):result+=ancestors(parent,seen)
        return result
    def resolve(owner,name,desc):
        for current in ancestors(owner):
            if (current,name,desc) in methods and not methods[(current,name,desc)]:return current
        return owner
    candidates={}
    for (owner,name,desc),static in methods.items():
        if static or name.startswith('<'):continue
        for ancestor in ancestors(owner):candidates[mangle(ancestor,name,desc)]=(ancestor,name,desc)
    called=set();files={}
    for path in folder.glob('*.cpp'):
        value=path.read_text(encoding='utf8')
        def dispatch(match):
            symbol=match[1]
            if symbol not in candidates:return symbol
            called.add(symbol);return 'sjc_virtual_'+symbol
        value=re.sub(r'/\*sjc_virtual\*/([a-zA-Z0-9_]+)',dispatch,value)
        def field(match):
            owner,name,desc=match.group(1,2,3)
            for actual in ancestors(owner):
                if (actual,name,desc) in fields:return '"'+actual+'.'+name+':'+desc+'"'
            return match[0]
        value=re.sub(r'"([^".]+)\.([^":]+):([^" ]+)"',field,value)
        files[path]=value
    declarations=['\n// Typed native virtual method dispatch.','const char* sjc_classof(jref);','jint sjc_is_a(const char*,const char*);']
    implementation=['#include "j2me_glue.h"','#include <cstring>']
    for symbol in sorted(called):
        owner,name,desc=candidates[symbol];ret,args=parameters(desc)
        signature=ret+' sjc_virtual_'+symbol+'(jref p_this'+''.join(', '+t+' p'+str(i) for i,t in enumerate(args))+')'
        declarations.append(signature+';')
        implementation += [signature+' {','    const char* actual=sjc_classof(p_this);']
        callargs='p_this'+''.join(', p'+str(i) for i in range(len(args)))
        for concrete in sorted(classes):
            if owner not in ancestors(concrete):continue
            target=resolve(concrete,name,desc)
            if target==owner:continue
            call=mangle(target,name,desc)+'('+callargs+')'
            implementation.append('    if(actual && strcmp(actual,"'+concrete+'") == 0) { '+('return '+call+';' if ret!='void' else call+'; return;')+' }')
        fallback=mangle(resolve(owner,name,desc),name,desc)+'('+callargs+')'
        implementation+=['    '+('return '+fallback+';' if ret!='void' else fallback+';'),'}']
    implementation += ['jint sjc_is_a(const char* actual,const char* expected) {','    if(!actual || !expected)return 0;','    if(strcmp(actual,expected)==0)return 1;']
    for concrete in sorted(classes):
        parents=ancestors(concrete)[1:]
        if parents:implementation.append('    if(strcmp(actual,"'+concrete+'") == 0) return '+ ' || '.join('strcmp(expected,"'+parent+'") == 0' for parent in parents)+';')
    implementation+=['    return 0;','}']
    for path,value in files.items():path.write_text(value,encoding='utf8')
    header.write_text(text+'\n'.join(declarations)+'\n',encoding='utf8')
    glue=folder/'j2me_glue.cpp';value=glue.read_text(encoding='utf8')
    value=value.replace('static J2MEObject* obj_cast', '''#include <mutex>
static std::mutex sjc_types_mutex;
static std::unordered_map<jref,const char*> sjc_types;
const char* sjc_classof(jref object) {
    std::lock_guard<std::mutex> lock(sjc_types_mutex);
    auto found=sjc_types.find(object);
    return found==sjc_types.end()?nullptr:found->second;
}
static J2MEObject* obj_cast''',1)
    value=value.replace('    o->class_name = class_name;','    o->class_name = class_name;\n    { std::lock_guard<std::mutex> lock(sjc_types_mutex); sjc_types[o]=class_name; }',1)
    value=re.sub(r'jint j2me_instanceof\(jref obj, const char\* class_name\) \{[\s\S]*?\n\}', 'jint j2me_instanceof(jref obj,const char* class_name) {\n    return sjc_is_a(sjc_classof(obj),class_name);\n}',value,count=1)
    glue.write_text(value,encoding='utf8')
    (folder/'sjc_dispatch.cpp').write_text('\n'.join(implementation)+'\n',encoding='utf8')
    print('Native virtual call targets:',len(called),'classes:',len(classes),flush=True)
    return len(called)

if __name__=='__main__':
    import sys
    apply(sys.argv[1])
