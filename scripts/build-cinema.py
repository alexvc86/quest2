"""Run with Blender --background --python scripts/build-cinema.py.
Real-scale stadium cinema seen from a centre seat, 7.5 m from the screen.
Exports the editable scene and a compact, dependency-free GLES triangle mesh.
Blender: +Y toward the screen, +Z up, eye at the origin. Runtime: -Z forward, +Y up.
The screen itself stays an XR layer; SCREEN_* must match kCinema* in cinema.h.
"""
import bpy
import math
import pathlib
import struct
from mathutils import Vector

ROOT = pathlib.Path(__file__).resolve().parents[1]
SCREEN_Y, SCREEN_W, SCREEN_Z = 7.5, 9.6, 0.35   # plane distance, aperture width, centre height
SCREEN_H = SCREEN_W * 9 / 16
EYE = 1.2            # eye height above the floor of the viewer's row
ROW, RAKE = 1.1, 0.34  # row pitch and rise per row (keeps every sightline clear)
HALF = 6.8           # half width of the auditorium
FIRST, LAST = -2, 6  # rows behind (-) and in front (+) of the viewer
CEIL = 4.05

bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)

def material(name, color, emission=0):
    m = bpy.data.materials.new(name); m.diffuse_color = (*color, 1)
    m.use_nodes = True
    bsdf = next((n for n in m.node_tree.nodes if n.type == 'BSDF_PRINCIPLED'), None) or m.node_tree.nodes.new('ShaderNodeBsdfPrincipled')
    bsdf.inputs['Base Color'].default_value = (*color, 1)
    bsdf.inputs['Roughness'].default_value = .82
    if emission:
        bsdf.inputs['Emission Color'].default_value = (*color, 1)
        bsdf.inputs['Emission Strength'].default_value = emission
    m['emission'] = emission
    return m

carpet = material('Charcoal carpet', (.030, .032, .042))
wall = material('Dark acoustic fabric', (.020, .022, .032))
velvet = material('Wine velvet', (.085, .012, .018))
wood = material('Smoked walnut', (.075, .042, .024))
metal = material('Brushed dark bronze', (.060, .046, .030))
seat = material('Deep burgundy upholstery', (.075, .014, .022))
led = material('Warm aisle lighting', (.30, .14, .045), 1.2)
black = material('Screen surface', (.002, .002, .003))
booth = material('Projection window', (.55, .50, .38), .9)

def mesh(name, verts, faces, mat):
    data = bpy.data.meshes.new(name); data.from_pydata(verts, [], faces); data.update()
    obj = bpy.data.objects.new(name, data); bpy.context.collection.objects.link(obj); obj.data.materials.append(mat)
    return obj

def box(name, c, s, mat):
    """Axis-aligned cuboid from centre c and size s (no operators, so hundreds are cheap)."""
    x0, x1, y0, y1, z0, z1 = c[0]-s[0]/2, c[0]+s[0]/2, c[1]-s[1]/2, c[1]+s[1]/2, c[2]-s[2]/2, c[2]+s[2]/2
    v = [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)]
    return mesh(name, v, [(0,3,2,1),(4,5,6,7),(0,1,5,4),(1,2,6,5),(2,3,7,6),(3,0,4,7)], mat)

def floor_z(k): return -EYE - RAKE * k
def row_y(k): return ROW * k
Y0, Y1 = row_y(FIRST) - ROW / 2, row_y(LAST) + ROW / 2   # first/last platform edge
STAGE_Y = SCREEN_Y + .15                                   # front wall plane
ZLOW = floor_z(LAST) - .6

# Stepped floor: one carpeted platform per row, aisle step lights on the risers.
for k in range(FIRST, LAST + 1):
    h = floor_z(k)
    box('Row platform', (0, row_y(k), (h + ZLOW) / 2), (2 * HALF, ROW, h - ZLOW), carpet)
    for side in (-1, 1):
        box('Aisle step light', (side * 3.0, row_y(k) + ROW / 2 - .04, h + .012), (.8, .05, .02), led)
        box('Wall aisle light', (side * 6.3, row_y(k) + ROW / 2 - .04, h + .012), (.8, .05, .02), led)
stage_top = floor_z(LAST) - .12
box('Stage floor', (0, (row_y(LAST) + ROW / 2 + STAGE_Y) / 2, (stage_top + ZLOW) / 2), (2 * HALF, STAGE_Y - row_y(LAST) - ROW / 2, stage_top - ZLOW), wood)

# Shell: side walls with walnut slats over dark fabric, back wall, ceiling, front wall.
mid_y, depth = (Y0 + STAGE_Y) / 2, STAGE_Y - Y0
zc, zh = (ZLOW + CEIL) / 2, CEIL - ZLOW
for side in (-1, 1):
    box('Side wall', (side * (HALF + .05), mid_y, zc), (.1, depth, zh), wall)
    y = Y0 + .4
    while y < SCREEN_Y - .6:
        box('Acoustic slat', (side * (HALF - .06), y, zc + .3), (.12, .16, zh - 1.1), wood)
        y += .52
    box('Ceiling cove', (side * (HALF - .45), mid_y, CEIL - .08), (.06, depth - .6, .04), led)
    box('Wall wash', (side * (HALF - .14), mid_y, floor_z(0) + 2.3), (.03, depth - 1.6, .03), led)
box('Back wall', (0, Y0 - .05, zc), (2 * HALF, .1, zh), wall)
box('Projection window', (0, Y0 + .01, 2.55), (.9, .02, .45), booth)
box('Ceiling', (0, mid_y, CEIL + .05), (2 * HALF + .2, depth, .1), carpet)
box('Front wall', (0, STAGE_Y + .05, zc), (2 * HALF, .1, zh), wall)

# Screen surface with a thin masking border, and pleated curtains at both sides.
box('Screen surface', (0, SCREEN_Y + .06, SCREEN_Z), (SCREEN_W + .4, .04, SCREEN_H + .4), black)
for name, c, s in [('Frame top', (0, SCREEN_Y + .05, SCREEN_Z + SCREEN_H / 2 + .22), (SCREEN_W + .5, .06, .06)),
                   ('Frame bottom', (0, SCREEN_Y + .05, SCREEN_Z - SCREEN_H / 2 - .22), (SCREEN_W + .5, .06, .06))] + \
                  [('Frame side', (s_ * (SCREEN_W / 2 + .22), SCREEN_Y + .05, SCREEN_Z), (.06, .06, SCREEN_H + .5)) for s_ in (-1, 1)]:
    box(name, c, s, metal)
n = 60
for side in (-1, 1):
    verts = []
    for i in range(n + 1):
        x = side * (SCREEN_W / 2 + .45 + (HALF - SCREEN_W / 2 - .45) * i / n)
        y = STAGE_Y - .12 + .1 * math.sin(i * math.pi / 2)
        verts.extend([(x, y, stage_top), (x, y, CEIL - .1)])
    mesh('Pleated curtain', verts, [(2*i, 2*i+2, 2*i+3, 2*i+1) for i in range(n)], velvet)
box('Valance', (0, STAGE_Y - .1, CEIL - .35), (2 * HALF, .22, .55), velvet)

# Seats: three blocks per row, real-world sizes (0.56 m pitch).
PITCH = .56
blocks = [[(i - 4) * PITCH for i in range(9)],
          [-(2.52 + .9 + .28 + i * PITCH) for i in range(4)],
          [2.52 + .9 + .28 + i * PITCH for i in range(4)]]
for k in range(FIRST, LAST + 1):
    h, y = floor_z(k), row_y(k)
    for xs in blocks:
        for x in xs:
            box('Seat base', (x, y, h + .19), (.44, .40, .38), metal)
            box('Seat cushion', (x, y + .02, h + .45), (.50, .52, .14), seat)
            box('Seat back', (x, y - .29, h + .72), (.50, .13, .66), seat)
        for j in range(len(xs) + 1):
            ax = (xs[0] - PITCH / 2) + j * PITCH
            box('Armrest', (ax, y, h + .63), (.06, .52, .05), metal)

# Editable source and a reference camera render (the preview screen is never exported).
scene = bpy.context.scene
scene.world.color = (.055, .065, .09)
mesh('PreviewScreen', [(-SCREEN_W/2, SCREEN_Y, SCREEN_Z-SCREEN_H/2), (SCREEN_W/2, SCREEN_Y, SCREEN_Z-SCREEN_H/2),
                       (SCREEN_W/2, SCREEN_Y, SCREEN_Z+SCREEN_H/2), (-SCREEN_W/2, SCREEN_Y, SCREEN_Z+SCREEN_H/2)],
     [(0, 1, 2, 3)], material('Preview screen', (.55, .65, .9), 2.5))
for name, loc, energy, color, size in [('Screen fill', (0, 5.5, 1), 900, (.50, .65, 1), 8), ('Warm ceiling', (0, 1, 3.8), 600, (1, .55, .25), 8)]:
    bpy.ops.object.light_add(type='AREA', location=loc); o = bpy.context.object; o.name = name; o.data.energy = energy; o.data.color = color; o.data.shape = 'DISK'; o.data.size = size
    o.rotation_euler = (Vector((0, 0, -1)) - o.location).to_track_quat('-Z', 'Y').to_euler()
bpy.ops.object.camera_add(location=(0, 0, 0)); camera = bpy.context.object
camera.rotation_euler = (Vector((0, SCREEN_Y, SCREEN_Z)) - camera.location).to_track_quat('-Z', 'Y').to_euler(); camera.data.lens = 18; scene.camera = camera
scene.render.engine = 'CYCLES'; scene.cycles.samples = 16
scene.render.resolution_x = 1440; scene.render.resolution_y = 900; scene.render.resolution_percentage = 100
scene.render.image_settings.file_format = 'PNG'; scene.render.filepath = str(ROOT / 'assets/source/cinema-preview.png')
scene.view_settings.view_transform = 'AgX'
bpy.ops.wm.save_as_mainfile(filepath=str(ROOT / 'assets/source/cinema-v1.blend'))

# Static ambient shading baked into vertex colors; dynamic screen wash is added in GLES.
vertices = []; depsgraph = bpy.context.evaluated_depsgraph_get()
for obj in list(scene.objects):
    if obj.type != 'MESH' or obj.name.startswith('Preview'): continue
    evaluated = obj.evaluated_get(depsgraph); data = evaluated.to_mesh(); data.calc_loop_triangles()
    normal_matrix = obj.matrix_world.to_3x3().inverted().transposed()
    for tri in data.loop_triangles:
        mat = data.materials[tri.material_index]; base = mat.diffuse_color[:3]; emit = float(mat.get('emission', 0))
        for index in tri.vertices:
            p = obj.matrix_world @ data.vertices[index].co; nrm = (normal_matrix @ tri.normal).normalized()
            # Broad overhead and screen-side fill; darker toward the floor and the rear.
            ambient = .20 + .22 * max(0, nrm.z) + .20 * max(0, nrm.dot(Vector((0, .7, .7))))
            if p.z < floor_z(0) + .5: ambient *= .75
            vertices.extend((p.x, p.z, -p.y, nrm.x, nrm.z, -nrm.y, *base, emit, ambient))
    evaluated.to_mesh_clear()
target = ROOT / 'android/app/src/main/assets/cinema-v1.mesh'
with target.open('wb') as out:
    out.write(b'QDC1'); out.write(struct.pack('<I', len(vertices) // 11)); out.write(struct.pack('<%sf' % len(vertices), *vertices))
print('Exported', len(vertices) // 33, 'triangles to', target, flush=True)
bpy.ops.render.render(write_still=True)
