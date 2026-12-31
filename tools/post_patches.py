"""Hand fixes reapplied to freshly regenerated game sources (idempotent)."""
import sys
from pathlib import Path

def replace_body(path, signature, body):
    text = path.read_text(encoding='utf-8')
    start = text.index(signature + '\n{')
    end = text.index('\n}\n', start) + 3
    new = text[:start] + signature + '\n{\n' + body + '\n}\n' + text[end:]
    if new != text:
        path.write_text(new, encoding='utf-8')
        print('patched', path.name, signature[:60], flush=True)

PATCHES = {
    'runners': [
        # The game's low-memory drawRGB fallback copies through a shared scratch array; MIDP's
        # native drawRGB handles offset, clipping and translation directly.
        ('g.cpp', 'void g__a___Ljavax_microedition_lcdui_Graphics_II_IIIIIIIIZ_V(jref p0, jint p1, jint p2, jref p3, jint p4, jint p5, jint p6, jint p7, jint p8, jint p9, jint p10, jint p11)',
         '    j2me_gfx_draw_rgb(p0,p3,p5+p6*p4,p4,p7,p8,p9,p10,p11);'),
    ],
    'golf': [
        # cacheSponge reads from mInputStream after loadObject() already closed it. On a phone
        # that read throws, the catch swallows it and the game keeps loading from the stream.
        # This runtime has no exception unwinding, so the read "succeeds" with nothing and the
        # game marks an all-zero cache as ready. Skipping it reproduces the device behaviour.
        ('Coral_Util_crlResourceManager.cpp', 'void Coral_Util_crlResourceManager__cacheSponge____V(jref p_this)',
         '    (void)p_this;'),
    ],
}

def apply(ident, dest):
    if ident=='shadow':
        p=Path(dest)/'SOCD2_a.cpp'
        s=p.read_text()
        if 'sjc_stage_width' not in s:
            assert s.count('v1 = 240;')==1
            s=s.replace('v1 = 240;', 'v1 = sjc_stage_width(nullptr);')
            s=s.replace('j2me_put_field_jref(v5, "SOCD2/a.m:', 'sjc_stage_width(v8);\n    j2me_put_field_jref(v5, "SOCD2/a.m:')
            s=s.replace('v15 = ((jint)v13) >> (v14 & 31);','v15 = sjc_stage_width(nullptr)/2;')
            p.write_text('extern "C" int sjc_stage_width(void*);\n'+s)

    if ident=='kart':
        p=Path(dest)/'a.cpp'
        s=p.read_text()
        if 'sjc_kart_view' not in s:
            # Offset track polygons and racers together, then restore screen space for gauges.
            a=s.index('    bb_2535:;\n    v1057 = (jref)local_1;')
            b=s.index('    bb_3676:;\n    v1659 = (jref)local_1;',a)
            c=s.index('    sjc_pc = 4624;',b)
            import re
            world=s[a:b].replace('v1065 = j2me_get_field_jint(v1064, "a.k:I");','v1065 = sjc_kart_view(0);').replace('v1068 = (jref)local_0;', 'sjc_kart_view(1); v1068 = (jref)local_0;')
            hud=re.sub(r'j2me_get_field_jint\(v[0-9]+, "a.k:I"\)', 'sjc_kart_view(0)',s[b:c]).replace('v1844 = (jref)local_1;', 'sjc_kart_view(0); v1844 = (jref)local_1;')
            p.write_text('extern "C" int sjc_kart_view(int);\n'+s[:a]+world+hud+s[c:])

        s=p.read_text()
        if 'sjc_kart_view(2)' not in s:
            i=s.index('    bb_2535:;\n    v1057 = (jref)local_1;')
            j=s.index('    bb_4736:;',i)
            block=s[i:j]
            # Two additional rows and columns cover the rotated view as well.
            for var,old,new in [(1117,9,25),(1118,16,36),(1126,3,5),(1131,3,5),
                                (1136,4,6),(1141,4,6),(1128,1,2),(1133,1,2),(1138,1,2),(1143,1,2)]:
                a=f'v{var} = {old};'
                assert block.count(a)==1
                block=block.replace(a,f'v{var} = sjc_kart_view(3)>240 ? {new} : {old};')
            block=block.replace('v1234 = v1228 + v1233;', 'v1234 = v1228 + v1233;\n    if(sjc_kart_view(3)>240 && (v1228<0 || v1228>=11 || v1231<0 || v1231>=9)) v1234=98;')
            p.write_text(s[:i]+block+s[j:].replace('bb_4736:;', 'bb_4736:;\n    sjc_kart_view(2);',1))
        s=p.read_text()
        if 'v1321 = (jint)phi_2569 + 1;' not in s:
            # Vertex projection uses the original signed offsets plus one,
            # independently of the larger tile enumeration stride.
            for n,axis in [(1321,2569),(1337,2573),(1366,2569),(1395,2573)]:
                import re
                s,count=re.subn(rf'v{n} = j2me_i(?:rem|div)\(v{n-2}, v{n-1}\);',f'v{n} = (jint)phi_{axis} + 1;',s)
                assert count==1
            p.write_text(s)
    if ident == 'unleashed':
        # The tile cache needs the expanded viewport while loading. Menus still use 640.
        for filename, before, after in [
            ('g.cpp','v360 = (jint)e__b____I();','v360 = sjc_unleashed_width(true, e__b____I());'),
            ('g.cpp','v1070 = 620;\n    v1071 = 420;','v1070 = (jint)e__b____I() - 20;\n    v1071 = 420;'),
            ('g.cpp','v1075 = 620;\n    v1076 = 420;','v1075 = (jint)e__b____I() - 20;\n    v1076 = 420;'),
            ('e.cpp','v0 = j2me_get_static_jint("e.f:I");','v0 = sjc_unleashed_width(false, j2me_get_static_jint("e.f:I"));')]:
            path = Path(dest) / filename
            source = path.read_text(encoding='utf-8')
            if after not in source:
                assert source.count(before) == 1, filename
                path.write_text('extern "C" int sjc_unleashed_width(bool, int);\n' + source.replace(before, after), encoding='utf-8')
    for name, signature, body in PATCHES.get(ident, []):
        replace_body(Path(dest) / name, signature, body)

if __name__ == '__main__':
    root = Path(__file__).resolve().parents[1]
    apply(sys.argv[1], root / 'src/regenerated' / sys.argv[1])
