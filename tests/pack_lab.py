#!/usr/bin/env python3
"""Prepare a private D3D9 lab for matched grids or a 2:1 resolution ratio.

The denser map sets the central 512-texel crop. For matched short strips
the crop side equals the map height, displayed isotropically at 2x or 4x.
Both maps share normalized UVs and the explicit mip index. Never launch Windows or upload results.
"""
import argparse
import ast
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import tempfile


HERE = Path(__file__).resolve().parent
ROOT = HERE.parent
DEFAULT = (
    'fc1f7b74:c3e1033c',  # tile
    '4ca101b6:600bb116',  # marble
    '09b78fe1:53d5ce92',  # wood
    '0ee03349:37b3f468',  # old stone
    '570fea68:f7b6c587',  # plaster, RG normal
)
SIDE = 512
STRIPS = ((1024, 128), (512, 128), (512, 256))
VS = """
void main(float4 p : POSITION0, float2 uv : TEXCOORD0,
          out float4 clip : POSITION0, out float2 tc : TEXCOORD0) {
    clip = p;
    tc = uv;
}
"""
PS = """
sampler2D diffuseMap : register(s0);
sampler2D normalMap : register(s1);
float4 mode : register(c0); // explicit mip, AG, raw diffuse, raw normal
float4 main(float2 uv : TEXCOORD0) : COLOR0 {
    float4 coord = float4(uv, 0.0, mode.x);
    float4 color = tex2Dlod(diffuseMap, coord);
    float4 packed = tex2Dlod(normalMap, coord);
    float2 xy = lerp(packed.rg, packed.ag, mode.y) * 2.0 - 1.0;
    float3 n = float3(xy, sqrt(saturate(1.0 - dot(xy, xy))));
    float strength = 0.27 + 1.15 * saturate(dot(n, float3(0.90, -0.30, 0.32)));
    float4 lit = float4(color.rgb * strength, color.a);
    return lerp(lerp(lit, color, mode.z), packed, mode.w);
}
"""


def require(condition, message):
    if not condition:
        raise ValueError(message)


def shader(folder, stage, source, *, dual=False):
    code = subprocess.run(['vkd3d-compiler', '-x', 'hlsl', '-p', stage + '_3_0',
                           '-b', 'd3dbc', '-o', '-'], cwd=folder, input=source.encode(),
                          stdout=subprocess.PIPE, check=True).stdout
    words = struct.unpack('<%dI' % (len(code) // 4), code)
    require(words[0] == {'vs': 0xfffe0300, 'ps': 0xffff0300}[stage] and words[-1] == 0xffff,
            'Invalid shader model')
    if stage == 'ps':
        asm = subprocess.run(['vkd3d-compiler', '-x', 'd3dbc', '-b', 'd3d-asm', '-o', '-'],
                             cwd=folder, input=code, stdout=subprocess.PIPE, check=True).stdout
        if dual:
            samples = re.findall(rb'^texld .*?, s(\d+)$', asm, re.M)
            require(sorted(samples) == [b'0', b'0', b'1'] and asm.count(b'texld') == 3,
                    'Expected two projected normal samples and one color with implicit LOD')
        else:
            require(asm.count(b'texldl ') == 2, 'Expected two explicit mip samples')
    return 'static const DWORD %s_code[] = {%s};\n' % (
        stage, ','.join('0x%08x' % word for word in words))


def layer():
    # Extract the literal, without executing the build script.
    module = ast.parse((ROOT / 'tools/overlay_proxy.py').read_text(encoding='utf-8'))
    blocks = [ast.literal_eval(node.value) for node in module.body if isinstance(node, ast.Assign)
              and any(isinstance(t, ast.Name) and t.id == 'LAYER' for t in node.targets)]
    require(len(blocks) == 1 and 'static BYTE *rpTexture(' in blocks[0], 'Missing loader fragment')
    return blocks[0].encode()


def digest(blob):
    return hashlib.sha256(blob).hexdigest()


def compatible_grid(diffuse, normal):
    a = diffuse['width'], diffuse['height']
    b = normal['width'], normal['height']
    if min(*a, *b) < SIDE:
        return a == b and a in STRIPS
    return a == b or a == (2*b[0], 2*b[1]) or b == (2*a[0], 2*a[1])


def inspect_map(folder, base, overlay, key, role, index):
    name = key + '.tex'
    files = [src / name for src in (base, overlay)]
    for path in files:
        require(not path.is_symlink() and path.is_file() and 20 < path.stat().st_size <= 32 << 20,
                'Missing, unsafe or oversized map ' + key)
    a, b = [path.read_bytes() for path in files]
    require(a[:20] == b[:20] and len(a) == len(b), 'Mismatched HD01 header or length ' + key)
    magic, w, h, tag, levels = struct.unpack_from('<4sII4sI', a)
    require(magic == b'HD01' and tag in (b'DXT1', b'DXT5'), 'Unsupported format ' + key)
    require(((w, h) in STRIPS or all(SIDE <= d <= 8192 and not d & (d-1) for d in (w, h)))
            and 2 <= levels <= max(w, h).bit_length(), 'Expected power-of-two mip chain ' + key)
    if index is not None:
        entry = index.get(name, {})
        require(all(entry.get(k) == v for k, v in dict(key=key, role=role, width=w, height=h,
                    format=tag.decode(), mips=levels, bytes=len(a), header='ok').items()),
                'Unexpected inventory entry ' + key)
    offset, changed = 20, []
    for level in range(levels):
        x, y = max(w >> level, 1), max(h >> level, 1)
        stride = 8 if tag == b'DXT1' else 16
        end = offset + ((x+3)//4)*((y+3)//4)*stride
        require(end <= len(a), 'Truncated mip ' + key)
        if memoryview(a)[offset:end] != memoryview(b)[offset:end]:
            changed.append(level)
        offset = end
    require(offset == len(a) and changed and changed[0] == 0 and changed[-1]+1 < levels,
            'Expected changed mip 0 and identical tail ' + key)
    for subdir, data in zip(('gfx_hd', 'gfx_r01'), (a, b)):
        (folder / subdir / name).write_bytes(data)
    return dict(key=key, role=role, width=w, height=h, format=tag.decode(), levels=levels,
                changed=changed, original_sha256=digest(a), overlay_sha256=digest(b))


def lighting(direction):
    if direction is None:
        direction = (.90, -.30, .32)
    require(len(direction)==3 and all(type(v) in (float,int) and -1<=v<=1 for v in direction)
            and .99 <= sum(v*v for v in direction) <= 1.01, 'Expected a unit light direction')
    text = ', '.join(map(str,direction))
    pattern = 'float3(0.90, -0.30, 0.32)'
    require(PS.count(pattern)==1, 'Expected one fixed direction in the fixture')
    # Bind the raw-readback CPU check to the same light as the shader.
    defines = ''.join('#define SUN_%s (%s)\n' % (k,v) for k,v in zip('XYZ',direction))
    return defines, PS.replace(pattern, 'float3('+text+')')


METAL_FILES = ('pack_gpu.c', 'pack_lab.py', 'motion_metric.h', 'metal_motion.h', 'metal.hlsl')


def prepare(base, overlay, out, pairs, inventory, *, mix=False, direction=None, metal=False):
    require(not metal or (not mix and pairs == ['e8a3f3e4:efd0a900']), 'Wrong metal fixture')
    require(not out.exists() and not out.is_symlink(), 'Choose a new private lab directory')
    require(all(p.is_dir() and not p.is_symlink() for p in (base, overlay)), 'Invalid inputs')
    base, overlay, out = base.resolve(), overlay.resolve(), out.resolve()
    require(base != overlay and not any(out.is_relative_to(p) for p in (base, overlay, ROOT))
            and not any(os.path.lexists(p / '.git') for p in (out, *out.parents)),
            'Use separate inputs and a local lab outside Git')
    require(0 < len(pairs) <= 16 and all(re.fullmatch('[0-9a-f]{8}:[0-9a-f]{8}', p)
                                       for p in pairs), 'Expected up to 16 diffuse:normal keys')
    require(len(set(':'.join(pairs).split(':'))) == 2*len(pairs), 'Duplicate key')
    index = None
    if inventory:
        index = {r['file']: r for r in json.loads(inventory.read_text())['items']}
    loader = layer()
    out.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=out.parent, prefix='.private-pack-') as name:
        folder = Path(name)
        for subdir in ('gfx_hd', 'gfx_r01'):
            (folder / subdir).mkdir()
        cases, init = [], []
        for pair in pairs:
            dk, nk = pair.split(':')
            d = inspect_map(folder, base, overlay, dk, 'diffuse', index)
            n = inspect_map(folder, base, overlay, nk, 'normal', index)
            if index:
                require(index[nk + '.tex'].get('pair') == dk, 'Incorrect normal assignment ' + pair)
            require(compatible_grid(d, n), 'Expected identical grids or a uniform 2:1 ratio ' + pair)
            tail = max(d['changed'][-1], n['changed'][-1]) + 1
            require(tail < min(d['levels'], n['levels']), 'No common unchanged mip ' + pair)
            cases.append(dict(diffuse=d, normal=n, tail=tail))
            init.append('    {0x%su, 0x%su, %d},' % (dk, nk, tail))
        (folder / 'overlay_layer.h').write_bytes(loader)
        sun, pixel = lighting(direction)
        shaders = sun + shader(folder, 'vs', VS) + shader(folder, 'ps', pixel)
        if metal:
            code = shader(folder, 'ps', (HERE/'metal.hlsl').read_text(), dual=True)
            shaders += code.replace('ps_code', 'metal_code')
        (folder / 'fixture.h').write_text('#define SIDE %d\n' % SIDE + shaders
            + 'static const Pair cases[] = {\n' + '\n'.join(init) + '\n};\n')
        (folder / 'gfx_auto.txt').write_text('gfx_roma01.dll\n')
        for script in ('run.sh', 'launch.sh'):
            shutil.copyfile(HERE / script, folder / script)
        env = dict(os.environ, TMPDIR=str(folder), TMP=str(folder), TEMP=str(folder))
        flags = []
        if mix or metal:
            flags = ['-DMATERIAL_MIX' if mix else '-DMATERIAL_METAL', '-Wl,--no-insert-timestamp']
        subprocess.run(['i686-w64-mingw32-gcc', '-std=c11', '-O2', '-Wall', '-Wextra', '-Werror', *flags,
                        '-static-libgcc', '-I.', str(HERE / 'pack_gpu.c'), '-o', 'pack.exe',
                        '-ld3d9', '-luser32', '-lm'], cwd=folder, env=env, check=True)
        exe = (folder / 'pack.exe').read_bytes()
        pe = struct.unpack_from('<I', exe, 60)[0]
        require(exe[:2] == b'MZ' and exe[pe:pe+6] == b'PE\x00\x00\x4c\x01', 'Expected i386 PE')
        manifest = dict(private=True, side=SIDE, layer_sha256=digest(loader),
                        exe_sha256=digest(exe), cases=cases)
        if mix:
            manifest['mix'] = {name:digest((HERE/name).read_bytes())
                               for name in ('pack_gpu.c','motion_metric.h','mix_motion.h','pack_lab.py')}
            manifest['fixture_sha256'] = digest((folder/'fixture.h').read_bytes())
        if metal:
            manifest['metal'] = {name:digest((HERE/name).read_bytes()) for name in METAL_FILES}
            manifest['fixture_sha256'] = digest((folder/'fixture.h').read_bytes())
        (folder / 'inputs.json').write_text(json.dumps(manifest, indent=2) + '\n')
        # Publish no links to the originals. The isolated launcher only sees this copy.
        require(not out.exists() and not out.is_symlink(), 'Lab path was taken')
        folder.rename(out)
    return dict(pairs=len(cases), tail_mips=[c['tail'] for c in cases],
                exe_sha256=manifest['exe_sha256'], gpu_run=False)


if __name__ == '__main__':
    os.umask(0o077)
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('gfx_hd', type=Path)
    cli.add_argument('gfx_r01', type=Path)
    cli.add_argument('lab', type=Path)
    cli.add_argument('--inventory', type=Path)
    cli.add_argument('--pair', action='append', metavar='DIFFUSE:NORMAL')
    args = cli.parse_args()
    try:
        print(json.dumps(prepare(args.gfx_hd, args.gfx_r01, args.lab,
                                 args.pair or DEFAULT, args.inventory)))
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        cli.error(str(error))
