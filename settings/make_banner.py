"""Build SlothSlot's 3D HOME Menu banner model (CGFX).

usage: make_banner.py <pycgfx checkout> <work folder>

Reads banner_backdrop.png and banner_sprite.png from the work folder (make_art.py draws them) and
writes banner.gltf and banner.cgfx there. The scene, in HOME's banner camera space (camera at
0, 1, 44.786 looking down -Z, 30 degree vertical field of view; the top screen spans about 40 x 24
units at z = 0):

  Backdrop  a dark rounded panel at z = -6, still.
  Sloth     the sloth-and-card sprite at z = 0, spinning around its vertical axis once every
            SPIN_SECONDS, like FBI's cube. The back is a second quad with mirrored UVs, so the art
            never shows reversed.

Both are unlit: the texture is shown as drawn, whatever HOME's banner lights do.
pycgfx (MIT, https://github.com/skyfloogle/pycgfx) does the conversion. Two things are patched
afterwards: the spin keys (pycgfx turns glTF quaternions into Euler angles, which can't express a
full turn) and the texture combiners (unlit). Opaque-or-cut-out textures use RGBA5551 instead of
pycgfx's default RGBA4, for smoother colour.
"""
from pathlib import Path
import base64
import json
import math
import struct
import sys

SPIN_SECONDS = 6.0
BACKDROP = (24.0, 12.0, -6.0)  # width, height, z
SPRITE = 8.5                   # side length
CENTER_Y = 1.0                 # the camera's height, so the model sits mid-screen

pycgfx_dir, work = Path(sys.argv[1]), Path(sys.argv[2])
sys.path.insert(0, str(pycgfx_dir))
import main as pycgfx  # noqa: E402
import gltflib  # noqa: E402
from PIL import Image  # noqa: E402
from cgfx.txob import TextureFormat  # noqa: E402
from cgfx.canm import RepeatMethod  # noqa: E402


def quad(w, h, z, back=False):
    """Two triangles facing +Z (or -Z with mirrored U for back). Returns positions, normals, uvs, indices."""
    x0, x1, y0, y1 = -w / 2, w / 2, CENTER_Y - h / 2, CENTER_Y + h / 2
    pos = [(x0, y0, z), (x1, y0, z), (x1, y1, z), (x0, y1, z)]
    if back:
        uv = [(1, 1), (0, 1), (0, 0), (1, 0)]
        nrm = [(0, 0, -1)] * 4
        idx = [0, 2, 1, 0, 3, 2]
    else:
        uv = [(0, 1), (1, 1), (1, 0), (0, 0)]
        nrm = [(0, 0, 1)] * 4
        idx = [0, 1, 2, 0, 2, 3]
    return pos, nrm, uv, idx


class Buffer:
    def __init__(self):
        self.data = bytearray()
        self.views, self.accessors = [], []

    def add(self, fmt, rows, kind, ctype, target=None, minmax=False):
        while len(self.data) % 4:
            self.data.append(0)
        start = len(self.data)
        for row in rows:
            self.data += struct.pack("<" + fmt, *(row if isinstance(row, tuple) else (row,)))
        view = {"buffer": 0, "byteOffset": start, "byteLength": len(self.data) - start}
        if target:
            view["target"] = target
        self.views.append(view)
        acc = {"bufferView": len(self.views) - 1, "componentType": ctype, "count": len(rows), "type": kind}
        if minmax:
            cols = list(zip(*(r if isinstance(r, tuple) else (r,) for r in rows)))
            acc["min"], acc["max"] = [min(c) for c in cols], [max(c) for c in cols]
        self.accessors.append(acc)
        return len(self.accessors) - 1


def primitive(buf, q, material):
    pos, nrm, uv, idx = q
    return {"attributes": {"POSITION": buf.add("fff", pos, "VEC3", 5126, 34962, True),
                           "NORMAL": buf.add("fff", nrm, "VEC3", 5126, 34962),
                           "TEXCOORD_0": buf.add("ff", uv, "VEC2", 5126, 34962)},
            "indices": buf.add("H", idx, "SCALAR", 5123, 34963), "material": material}


def write_gltf():
    buf = Buffer()
    bw, bh, bz = BACKDROP
    meshes = [
        {"name": "Backdrop", "primitives": [primitive(buf, quad(bw, bh, bz), 0)]},
        {"name": "Sloth", "primitives": [primitive(buf, quad(SPRITE, SPRITE, 0), 1),
                                         primitive(buf, quad(SPRITE, SPRITE, 0, back=True), 1)]},
    ]
    # Placeholder spin keys; the real ones are written into the CGFX below.
    times = buf.add("f", [0.0, SPIN_SECONDS], "SCALAR", 5126, None, True)
    rots = buf.add("ffff", [(0, 0, 0, 1), (0, 0, 0, 1)], "VEC4", 5126)
    model = {
        "asset": {"version": "2.0", "generator": "SlothSlot make_banner.py"},
        "scene": 0,
        "scenes": [{"nodes": [0, 1]}],
        "nodes": [{"name": "Backdrop", "mesh": 0}, {"name": "Sloth", "mesh": 1}],
        "meshes": meshes,
        "materials": [
            {"name": "BackdropMat", "alphaMode": "MASK", "alphaCutoff": 0.5,
             "pbrMetallicRoughness": {"baseColorTexture": {"index": 0}, "metallicFactor": 0, "roughnessFactor": 1}},
            {"name": "SlothMat", "alphaMode": "BLEND",
             "pbrMetallicRoughness": {"baseColorTexture": {"index": 1}, "metallicFactor": 0, "roughnessFactor": 1}},
        ],
        "textures": [{"source": 0, "sampler": 0}, {"source": 1, "sampler": 0}],
        "samplers": [{"magFilter": 9729, "minFilter": 9729, "wrapS": 33071, "wrapT": 33071}],
        "images": [{"uri": "banner_backdrop.png", "name": "Backdrop"}, {"uri": "banner_sprite.png", "name": "Sloth"}],
        "animations": [{"name": "Spin", "channels": [{"sampler": 0, "target": {"node": 1, "path": "rotation"}}],
                        "samplers": [{"input": times, "output": rots, "interpolation": "LINEAR"}]}],
        "buffers": [{"byteLength": len(buf.data),
                     "uri": "data:application/octet-stream;base64," + base64.b64encode(bytes(buf.data)).decode()}],
        "bufferViews": buf.views,
        "accessors": buf.accessors,
    }
    path = work / "banner.gltf"
    path.write_text(json.dumps(model, indent=1))
    return path


def to_txob(im, format=TextureFormat.RGBA4, mipmaps=1, _orig=pycgfx.swizzler.to_txob):
    alpha = im.convert("RGBA").getchannel("A")
    hard = not any(alpha.histogram()[1:255])
    return _orig(im, TextureFormat.RGBA5551 if hard else TextureFormat.RGBA4, mipmaps)


def main():
    for name in ("banner_backdrop.png", "banner_sprite.png"):
        size = Image.open(work / name).size
        assert all(v in (8, 16, 32, 64, 128, 256) for v in size), f"{name} must be power-of-two sized, is {size}"
    pycgfx.swizzler.to_txob = to_txob
    gltf = gltflib.GLTF.load(str(write_gltf()), load_file_resources=True)
    cgfx = pycgfx.convert_gltf(gltf)

    # Unlit: texture (combiner 0) passes straight through combiners 1 and 2.
    for model_name in cgfx.data.models:
        model = cgfx.data.models[model_name]
        for material_name in model.materials:
            for stage in (1, 2):
                c = model.materials[material_name].fragment_shader.texture_combiners[stage]
                c.src_rgb, c.combine_rgb = 0xFFF, 0  # replace with the previous stage, as unused stages do

    # The spin: Y from 0 to a full turn, linear, looping; X and Z stay 0.
    frames = SPIN_SECONDS * 60
    anim = cgfx.data.skeletal_animations["COMMON"]
    anim.frame_size = frames
    anim.looping = True
    bone = anim.member_animations_data["Sloth"]
    for curve, end in ((bone.rot_x, 0.0), (bone.rot_y, 2 * math.pi), (bone.rot_z, 0.0)):
        keys = curve.segments[0].keys
        assert len(keys) == 2
        keys[0].frame, keys[0].value = 0.0, 0.0
        keys[1].frame, keys[1].value = frames, end
        curve.start_frame = curve.segments[0].start_frame = 0.0
        curve.end_frame = curve.segments[0].end_frame = frames
        curve.post_repeat_method = RepeatMethod.Repeat

    data = pycgfx.write(cgfx)
    assert len(data) < 512 * 1024, f"banner.cgfx is {len(data)} bytes; HOME's limit is 512 KiB"
    (work / "banner.cgfx").write_bytes(data)
    print(f"banner.cgfx: {len(data)} bytes, spin {SPIN_SECONDS}s")


if __name__ == "__main__":
    main()
