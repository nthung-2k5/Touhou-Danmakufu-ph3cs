#!/usr/bin/env python3
"""Converts a Metasequoia (.mqo) model to Wavefront .obj + .mtl (the engine loads models through Assimp, which has no .mqo
reader). Handles what the original scripts' background models use: one or more objects of triangles/quads with per-corner UVs
and materials with a texture. Textures given as .bmp are converted to .png next to the output (needs Pillow).

    mqo2obj.py model.mqo [out_directory]

The geometry is written unchanged (MQO is right-handed like OBJ; the engine's loader flips to its own convention) and UVs are
turned from MQO's top-down v into OBJ's bottom-up v (the loader flips them back).
"""
import os
import re
import sys


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 1

    src = sys.argv[1]
    out_dir = sys.argv[2] if len(sys.argv) > 2 else os.path.dirname(os.path.abspath(src))
    name = os.path.splitext(os.path.basename(src))[0]
    os.makedirs(out_dir, exist_ok=True)

    text = open(src, encoding='shift_jis', errors='replace').read()

    # --- materials ---
    materials = []
    m = re.search(r'^Material\s+\d+\s*\{(.*?)^\}', text, re.S | re.M)
    if m:
        for line in m.group(1).splitlines():
            line = line.strip()
            if not line:
                continue
            mat_name = re.match(r'"([^"]*)"', line).group(1)
            col = re.search(r'col\(([^)]*)\)', line)
            tex = re.search(r'tex\("([^"]*)"\)', line)
            rgb = [float(v) for v in col.group(1).split()[:3]] if col else [1.0, 1.0, 1.0]
            materials.append((mat_name, rgb, tex.group(1) if tex else None))

    mtl_lines = []
    for mat_name, rgb, tex in materials:
        mtl_lines.append(f'newmtl {mat_name}')
        mtl_lines.append('Kd {:.4f} {:.4f} {:.4f}'.format(*rgb))
        if tex:
            base, ext = os.path.splitext(os.path.basename(tex))
            if ext.lower() == '.bmp':
                from PIL import Image
                Image.open(os.path.join(os.path.dirname(os.path.abspath(src)), tex)).convert('RGBA').save(
                    os.path.join(out_dir, base + '.png'))
                tex = base + '.png'
            mtl_lines.append(f'map_Kd {os.path.basename(tex)}')
        mtl_lines.append('')
    open(os.path.join(out_dir, name + '.mtl'), 'w').write('\n'.join(mtl_lines))

    # --- objects ---
    obj_lines = [f'mtllib {name}.mtl']
    vertex_base = 0
    uv_base = 0
    for obj in re.finditer(r'^Object\s+"([^"]*)"\s*\{(.*?)^\}', text, re.S | re.M):
        body = obj.group(2)
        vm = re.search(r'vertex\s+(\d+)\s*\{(.*?)\}', body, re.S)
        if not vm:
            continue
        vertices = [l.split() for l in vm.group(2).strip().splitlines()]
        fm = re.search(r'face\s+(\d+)\s*\{(.*?)\n\s*\}', body, re.S)
        faces = fm.group(2).strip().splitlines() if fm else []

        obj_lines.append(f'o {obj.group(1)}')
        for x, y, z in vertices:
            obj_lines.append(f'v {x} {y} {z}')

        uv_lines = []
        face_lines = []
        last_material = None
        for face in faces:
            fv = re.search(r'V\(([^)]*)\)', face)
            fmat = re.search(r'M\((\d+)\)', face)
            fuv = re.search(r'UV\(([^)]*)\)', face)
            indices = [int(i) for i in fv.group(1).split()]
            uvs = [float(u) for u in fuv.group(1).split()] if fuv else [0.0] * (2 * len(indices))

            material = int(fmat.group(1)) if fmat else None
            if material != last_material and material is not None and material < len(materials):
                face_lines.append(f'usemtl {materials[material][0]}')
                last_material = material

            corners = []
            for k, index in enumerate(indices):
                uv_lines.append(f'vt {uvs[2 * k]:.6f} {1.0 - uvs[2 * k + 1]:.6f}')
                uv_base_index = uv_base + len(uv_lines)
                corners.append(f'{vertex_base + index + 1}/{uv_base_index}')
            face_lines.append('f ' + ' '.join(corners))

        obj_lines.extend(uv_lines)
        obj_lines.extend(face_lines)
        vertex_base += len(vertices)
        uv_base += len(uv_lines)

    open(os.path.join(out_dir, name + '.obj'), 'w').write('\n'.join(obj_lines) + '\n')
    print(f'{name}: {vertex_base} vertices, {uv_base} uvs -> {out_dir}')
    return 0


if __name__ == '__main__':
    sys.exit(main())
