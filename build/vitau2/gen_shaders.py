#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Traduz os shaders Cg do VitaU2 e do vita2d para GLSL ES 1.00 e gera a tabela em C.
Uso: gen_shaders.py <saida.h> <arquivo.cg>..."""
import re, sys, pathlib

TYPES = {'float4x4': 'mat4', 'float4': 'vec4', 'float3': 'vec3', 'float2': 'vec2'}
SIZE = {'mat4': 16, 'vec4': 4, 'vec3': 3, 'vec2': 2, 'float': 1}

def fnv(data):
    h = 0x811C9DC5
    for b in data:
        h = ((h ^ b) * 0x01000193) & 0xFFFFFFFF
    return h

def split_args(s):
    out, depth, cur = [], 0, ''
    for c in s:
        depth += c in '(['; depth -= c in ')]'
        if c == ',' and depth == 0: out.append(cur); cur = ''
        else: cur += c
    return [a.strip() for a in out + [cur] if a.strip()]

def body_glsl(s):
    s = re.sub(r'(?<![\w.])(\d+\.\d*(?:[eE][-+]?\d+)?|\d+)[fF]\b', lambda m: m[1] if '.' in m[1] else m[1] + '.0', s)
    s = re.sub(r'(?<![\w.])(\d+\.)(?!\d)', r'\g<1>0', s)
    for a, b in TYPES.items(): s = re.sub(r'\b%s\b' % a, b, s)
    s = re.sub(r'\btex2D\b', 'texture2D', s); s = re.sub(r'\blerp\b', 'mix', s)
    return s

def translate(path):
    raw = path.read_bytes()
    name = path.stem
    src = re.sub(r'/\*.*?\*/', '', re.sub(r'//[^\n]*', '', raw.decode('utf-8-sig')), flags=re.S)
    frag = name.endswith('_f')
    m = re.search(r'(\w+)\s+main\s*\(', src); assert m, name
    i, depth = m.end(), 1
    while depth: depth += (src[i] == '(') - (src[i] == ')'); i += 1
    args = split_args(src[m.end():i - 1]); helpers = src[:m.start()]
    k = src.index('{', i); semantic = src[i:k].strip(' :\n\t\r')
    body = src[k + 1:src.rindex('}')]
    decl, params, attr, off, unit, returns = [], [], 0, 0, 0, m[1] != 'void'
    out_pos = None; locals_ = []
    # O nome do varying vem da semantica (COLOR, TEXCOORDn), que e como o Cg liga os dois lados.
    for a in args:
        sem = a.split(':')[1].strip() if ':' in a else ''
        d = a.split(':')[0].split(); uniform = 'uniform' in d; out = 'out' in d
        d = [t for t in d if t not in ('uniform', 'out', 'in')]
        ty, var = TYPES.get(d[0], d[0]), d[1]; arr = re.match(r'(\w+)\[(\d+)\]', var)
        n = int(arr[2]) if arr else 1; var = arr[1] if arr else var
        if ty == 'sampler2D':
            u = re.match(r'TEXUNIT(\d+)', sem); u = int(u[1]) if u else unit; unit = u + 1
            decl.append(f'uniform sampler2D {var};'); params.append((var, 2, u, 0, 0, 0))
        elif uniform:
            decl.append(f'uniform {ty} {var}{"[%d]" % n if arr else ""};')
            params.append((var, 1, 0, off, SIZE[ty], n)); off += SIZE[ty] * n
        elif frag:
            decl.append(f'varying {ty} v_{sem};'); body = re.sub(r'\b%s\b' % var, 'v_' + sem, body)
        elif out:
            if sem == 'POSITION': body = re.sub(r'\b%s\b' % var, 'gl_Position', body)
            else:
                decl.append(f'varying {ty} v_{sem};'); body = re.sub(r'\b%s\b' % var, 'v_' + sem, body)
        else:
            decl.append(f'attribute {ty} {var};'); params.append((var, 0, attr, 0, 0, 0)); attr += 1
    if returns:
        target = 'gl_FragColor' if frag else 'gl_Position'
        body = re.sub(r'\breturn\b([^;]*);', lambda r: f'{target} ={r[1]}; ' + ('return;' if frag else ''), body)
    if not frag:
        # Os alvos ficam com a linha 0 em cima, como na memoria do Vita.
        body += '\n    gl_Position.y = -gl_Position.y;\n'
    pre = ('precision mediump float;\n' if frag else '')
    pre += '#define saturate(x) clamp(x, 0.0, 1.0)\n#define mul(v, m) ((m) * (v))\n'
    text = pre + '\n'.join(decl) + '\n' + body_glsl(helpers) + '\nvoid main()\n{' + body_glsl(body) + '}\n'
    text = '\n'.join(l for l in text.splitlines() if l.strip()) + '\n'
    return dict(name=name, frag=frag, glsl=text, params=params, floats=off,
                id=fnv(name.encode()), src=fnv(raw), size=len(raw))

progs = [translate(pathlib.Path(p)) for p in sys.argv[2:]]
assert len({p['id'] for p in progs}) == len(progs)
with open(sys.argv[1], 'w') as f:
    f.write('/* Gerado por gen_shaders.py. */\n')
    for p in progs:
        f.write(f'static const Param params_{p["name"]}[] = {{\n')
        for q in p['params']: f.write('    {"%s", %d, %d, %d, %d, %d},\n' % q)
        f.write('    {0, 0, 0, 0, 0, 0}};\n')
    f.write('static const Prog progs[] = {\n')
    for p in progs:
        lit = '\n'.join('     "%s\\n"' % l.replace('\\', '\\\\').replace('"', '\\"') for l in p['glsl'].splitlines())
        f.write('    {0x%08xu, 0x%08xu, %d, "%s", %d, %d, params_%s,\n%s},\n' % (
            p['id'], p['src'], p['size'], p['name'], p['frag'], p['floats'], p['name'], lit))
    f.write('};\n#define PROG_COUNT %d\n' % len(progs))
    for p in progs:
        f.write('#define ID_%s 0x%08xu\n' % (p['name'], p['id']))
