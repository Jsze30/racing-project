# Draws one picture of the foliage sheet from the Poly Haven models listed in docs/sources/foliage.md.
# blender -b -Y --python Tools/Build/foliage_sheet.py -- MODELS OUT picture...
# Then, with every picture in OUT: blender -b -Y --python Tools/Build/foliage_sheet.py -- MODELS OUT sheet
import bpy, math, os, random, sys
import numpy as np
from mathutils import Euler, Matrix, Quaternion, Vector

models, out, *wanted = sys.argv[sys.argv.index('--') + 1:]
CELL, FINE = 512, 1024  # Pixels of a picture in the sheet, and of the drawing it is averaged from.
SHEET = ['leafA', 'leafB', 'leafC', 'leafD', 'bloomA', 'bloomB', 'firA', 'firB',
         'shrubA', 'shrubB', 'grass', 'weeds', 'crownA', 'crownB', 'spruceA', 'spruceB']
# Some models are in their brown season. This brings them to the green of the others.
TINT = {'leafC': (.83, 1.24, 1.70), 'crownB': (.83, 1.24, 1.70), 'shrubA': (.50, .84, .44), 'shrubB': (.50, .84, .44),
        'grass': (1.30, 1.55, 1.85), 'weeds': (.80, 1.10, 1.20),
        'firA': (1.02, 1.42, 1.62), 'firB': (1.02, 1.42, 1.62), 'spruceA': (.95, 1.32, 1.52), 'spruceB': (.95, 1.32, 1.52)}
scene = bpy.context.scene


def load(model, *names):
    with bpy.data.libraries.load(f'{models}/{model}/{model}.blend') as (there, here):
        here.objects = [n for n in names if n in there.objects]
    return {o.name: o for o in here.objects}


def spots_of(o):
    points = np.empty(len(o.data.vertices) * 3, np.float32)
    o.data.vertices.foreach_get('co', points)
    return points.reshape(-1, 3)


# Sprigs with the end of their stalk at the origin.
def cuttings(model, *names):
    made = list(load(model, *names).values())
    for o in made:
        points = spots_of(o)
        o.data.transform(Matrix.Translation(-Vector(points[np.argmin((points ** 2).sum(1))])))
    return made


# What a material shows: its own color, its relief as the camera sees it, or how open it lies to the light.
def paint(material, what):
    tree = material.node_tree
    nodes, links = tree.nodes, tree.links
    pick = lambda *ends: next((n for n in nodes if n.type == 'TEX_IMAGE' and n.image and
                               any(os.path.splitext(n.image.name)[0].endswith(e) for e in ends)), None)
    color, relief, cut = pick('_diff'), pick('_nor_gl'), pick('_alpha')
    target = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL' and n.is_active_output)
    glow = nodes.new('ShaderNodeEmission')
    if what == 'color':
        if color:
            links.new(color.outputs['Color'], glow.inputs['Color'])
        else:
            glow.inputs['Color'].default_value = (*material.diffuse_color[:3], 1)
    elif what == 'relief':
        shape = nodes.new('ShaderNodeNewGeometry')
        normal = shape.outputs['Normal']
        if relief:
            bump = nodes.new('ShaderNodeNormalMap')
            relief.image.colorspace_settings.name = 'Non-Color'
            links.new(relief.outputs['Color'], bump.inputs['Color'])
            normal = bump.outputs['Normal']
        # The camera looks along +Y with Z up. Right is X, down is -Z, and towards the camera is -Y.
        parts = nodes.new('ShaderNodeSeparateXYZ')
        links.new(normal, parts.inputs[0])
        whole = nodes.new('ShaderNodeCombineXYZ')
        for i, (axis, sign) in enumerate((('X', 1), ('Z', -1), ('Y', -1))):
            half = nodes.new('ShaderNodeMath')
            half.operation = 'MULTIPLY_ADD'
            half.inputs[1].default_value, half.inputs[2].default_value = .5 * sign, .5
            links.new(parts.outputs[axis], half.inputs[0])
            links.new(half.outputs[0], whole.inputs[i])
        links.new(whole.outputs[0], glow.inputs['Color'])
    else:
        open_ = nodes.new('ShaderNodeAmbientOcclusion')
        open_.samples = 8
        open_.inputs['Distance'].default_value = reach
        links.new(open_.outputs['AO'], glow.inputs['Color'])
    shader = glow.outputs[0]
    if cut:
        cut.image.colorspace_settings.name = 'Non-Color'
        holes, clear = nodes.new('ShaderNodeMixShader'), nodes.new('ShaderNodeBsdfTransparent')
        links.new(cut.outputs['Color'], holes.inputs[0])
        links.new(clear.outputs[0], holes.inputs[1])
        links.new(shader, holes.inputs[2])
        shader = holes.outputs[0]
    links.new(shader, target.inputs['Surface'])


def place(source, matrix):
    o = source.copy()
    o.matrix_world = matrix
    o.hide_render = False
    scene.collection.objects.link(o)
    return o


def twig(points, radius, material):
    curve = bpy.data.curves.new('twig', 'CURVE')
    curve.dimensions, curve.bevel_depth, curve.bevel_resolution = '3D', radius, 1
    line = curve.splines.new('POLY')
    line.points.add(len(points) - 1)
    for i, (dot, p) in enumerate(zip(line.points, points)):
        dot.co, dot.radius = (*p, 1), 1 - .75 * i / (len(points) - 1)
    curve.materials.append(material)
    scene.collection.objects.link(bpy.data.objects.new('twig', curve))


def plain(name, color):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    m.diffuse_color = (*color, 1)
    return m


# A branch in a square of two units, growing up from the middle of the lower edge. Sprigs sit on every side shoot.
# `spread` is how far the shoots reach, `size` how large a sprig is, and `gaps` the share of them that is missing.
def branch(rng, sprigs, bark, spread=.68, size=(.75, 1.2), gaps=.05, shoots=13, along=8, reach=1.80, thick=.015):
    bend, sway = rng.uniform(-.10, .10), rng.uniform(0, 6)
    axis = lambda t: Vector((bend * math.sin(3 * t) + .035 * math.sin(9 * t + sway), .10 * math.sin(4.1 * t + 1), -1 + reach * t))
    twig([axis(i / 20) for i in range(21)], thick, bark)
    # Most sprigs lean outwards. Some turn back and fill the middle.
    spots = [(axis(t), Vector((rng.uniform(-1, 1), 0, 1))) for t in (.16, .26, .35, .43, .5, .57, .63, .69, .75, .80, .85, .9, .95)]
    for i in range(shoots):
        t = .06 + .80 * (i + rng.uniform(-.45, .45)) / shoots
        side = 1 if i % 2 else -1
        # The outline is an egg, widest below its middle.
        wide = spread * math.sin(math.pi * min(1, (t + .20) / 1.2)) ** .6 * rng.uniform(.68, 1.05)
        rise = wide * rng.uniform(.30, .95) * (1.1 - .5 * t)
        start, depth, wave = axis(t), rng.uniform(-.26, .26), rng.uniform(0, 6)
        way = lambda u: start + Vector((side * wide * u, depth * u, rise * u - .22 * wide * u * u + .03 * u * math.sin(7 * u + wave)))
        twig([way(k / 9) for k in range(10)], thick * .42, bark)
        for k in range(along):
            u = .10 + .90 * (k + 1 + rng.uniform(-.4, .4)) / along
            aim = Vector((side * rng.choice((1, .8, .5, -.4)) + rng.uniform(-.4, .4), 0, .5 + rng.uniform(-.7, .6)))
            spots.append((way(min(u, 1)), aim))
    for p, aim in spots:
        if rng.random() < gaps:
            continue
        source = rng.choice(sprigs)
        # Sprigs lie with their stalk at the origin and their leaves along -Y or +Y. Show the face of the leaves.
        roll = Quaternion((0, 1, 0), rng.uniform(-.8, .8))
        face = Quaternion((1, 0, 0), math.radians(90) + rng.uniform(-.55, .55))
        q = Matrix.Rotation(math.atan2(-aim.x, aim.z), 4, 'Y').inverted() @ (face @ roll).to_matrix().to_4x4()
        s = rng.uniform(*size) * stretch
        place(source, Matrix.Translation(p) @ q @ Matrix.Diagonal((s, s, s, 1)))


# Five petals around a pale heart, a few of them together.
def flowers(rng):
    made = []
    for n in range(4):
        verts, faces, kinds = [], [], []
        for _ in range(rng.randint(5, 8)):
            at = Vector([rng.gauss(0, .035) for _ in range(3)])
            q = Euler((rng.uniform(-1, 1) + math.pi / 2, rng.uniform(-.8, .8), rng.uniform(0, 6)), 'XYZ').to_matrix()
            r = rng.uniform(.026, .038)
            for k in range(5):
                a = k * math.tau / 5
                ring = [(0, 0, 0), (.55, -.42, .10), (1, -.30, .22), (.90, 0, .16), (1, .30, .22), (.55, .42, .10)]
                base = len(verts)
                for x, y, z in ring:
                    verts.append(at + q @ (Matrix.Rotation(a, 3, 'Z') @ Vector((x * r, y * r, z * r))))
                faces.append(tuple(range(base, base + 6)))
                kinds.append(rng.choice((0, 0, 1, 2)))
            base = len(verts)
            for k in range(5):
                verts.append(at + q @ (Matrix.Rotation(k * math.tau / 5, 3, 'Z') @ Vector((.2 * r, 0, .16 * r))))
            faces.append(tuple(range(base, base + 5)))
            kinds.append(3)
        mesh = bpy.data.meshes.new('bloom')
        mesh.from_pydata(verts, [], faces)
        for name, color in (('a', (.86, .50, .60)), ('b', (.92, .66, .72)), ('c', (.78, .36, .48)), ('d', (.55, .16, .20))):
            mesh.materials.append(bpy.data.materials.get('petal-' + name) or plain('petal-' + name, color))
        mesh.polygons.foreach_set('material_index', kinds)
        made.append(bpy.data.objects.new('bloom', mesh))
    return made


# A whole crown on forked limbs, seen from the side: clumps of sprigs with sky between them.
def crown(rng, sprigs, bark):
    clumps = []
    for i in range(300):
        p = Vector((rng.uniform(-1, 1), rng.uniform(-1, 1), rng.uniform(-1, 1)))
        if .35 < p.length < 1:
            p = Vector((p.x * (.64 - .10 * p.z), p.y * .64, .10 + p.z * .62))
            if all((p - q).length > .31 for q, _ in clumps):
                clumps.append((p, rng.uniform(.14, .23)))
    for p, r in clumps:
        fork = Vector((p.x * .10, 0, -.62 + .30 * rng.random()))
        middle = fork.lerp(p, .55) + Vector((p.x * .10, 0, -.10))
        way = lambda u: fork.lerp(middle, u).lerp(middle.lerp(p, u), u)
        twig([way(k / 8) for k in range(9)], .013, bark)
        for _ in range(int(1000 * r * r)):
            out_ = Vector([rng.gauss(0, 1) for _ in range(3)]).normalized()
            at = p + Vector((out_.x * 1.1, out_.y, out_.z * .78)) * r * rng.random() ** .4
            aim = (out_ + p * .8 + Vector((0, 0, .25))).normalized()
            s = rng.uniform(.75, 1.2) * stretch * .62
            q = aim.to_track_quat('Y', 'Z').to_matrix().to_4x4() @ Matrix.Rotation(rng.uniform(-1, 1), 4, 'Y')
            place(rng.choice(sprigs), Matrix.Translation(at) @ q @ Matrix.Diagonal((s, s, s, 1)))
    twig([Vector((0, 0, -1)), Vector((.01, 0, -.8)), Vector((0, 0, -.55))], .030, bark)


# A whole tree, filling the picture. The model is a sapling: more of them turned around one stem make a grown tree.
def whole(source, turns, wide):
    box = [Vector(c) for c in source.bound_box]
    low, high = min(p.z for p in box), max(p.z for p in box)
    s = 1.97 / (high - low)
    for i in range(turns):
        # The later ones are lower, so that their limbs fall between those of the first.
        tall = 1 - .055 * i
        place(source, Matrix.Translation((0, 0, -.985)) @ Matrix.Rotation(2.4 * i, 4, 'Z') @ Matrix.Diagonal((s * wide, s * wide, s * tall, 1)) @ Matrix.Translation((0, 0, -low)))


def build(name):
    global reach, stretch  # How far the shade of a neighbour reaches, and how large the sprigs are.
    reach, stretch = .22, 1
    rng = random.Random(name)
    green = lambda: cuttings('tree_small_02', *(f'tree_small_02_leaves_{k}_LOD0' for k in 'abcd'))
    small = lambda: cuttings('island_tree_02', *(f'island_tree_leaves_{k}_LOD0' for k in 'abc'))
    bark = plain('stem', (.105, .078, .055))
    if name in ('leafA', 'leafB'):
        stretch = 1.5
        branch(rng, green(), bark)
    elif name == 'leafC':
        stretch = 2.4
        branch(rng, small(), bark)
    elif name == 'leafD':  # An airy tip for the edge of a crown.
        stretch = 1.6
        branch(rng, green(), bark, spread=.60, gaps=.30, shoots=9, along=6, thick=.011)
    elif name.startswith('bloom'):
        blooms, leaves = flowers(rng), green()
        stretch = 1.75
        branch(rng, blooms * 7 + leaves[3:], plain('cherry', (.075, .045, .040)), size=(.8, 1.3), gaps=.02, along=12)
    elif name.startswith('fir'):
        # A whole limb seen from above, flat, with its foot at the lower edge.
        reach = .10
        twigs = list(load('fir_sapling_medium', *(f'fir_sapling_medium_twigs_{k}_LOD0' for k in 'abc')).values())
        lay = [(o, fit(o)) for o in twigs]
        bend = rng.uniform(-.08, .08)
        axis = lambda t: Vector((bend * math.sin(3 * t), .03 * math.sin(5 * t), -1 + 1.72 * t))
        twig([axis(i / 14) for i in range(15)], .013, bark)
        count = 34 if name == 'firA' else 28
        for i in range(count):
            t = .10 + .88 * (i + rng.uniform(-.3, .3)) / count
            side = 1 if i % 2 else -1
            size = (.12 + .43 * math.sin(math.pi * min(1, (t + .32) / 1.32)) ** .9) * rng.uniform(.75, 1.1)
            o, flat = rng.choice(lay)
            turn = Matrix.Rotation(side * math.radians(rng.uniform(42, 66) - 22 * t), 4, 'Y') @ Matrix.Rotation(rng.uniform(-.35, .35), 4, 'X')
            place(o, Matrix.Translation(axis(min(t, 1))) @ turn @ Matrix.Diagonal((size * rng.choice((-1, 1)), size, size, 1)) @ Matrix.Translation((0, 0, 1)) @ flat)
        o, flat = lay[0]
        place(o, Matrix.Translation(axis(.93)) @ Matrix.Scale(.13, 4) @ Matrix.Translation((0, 0, 1)) @ flat)
    elif name.startswith('shrub'):
        leaves = load('shrub_04', *(f'shrub_04_{k}_LOD0' for k in 'abcd'))
        for i in range(210 if name == 'shrubA' else 240):
            # A mound: shoots start low and lean outwards.
            x = rng.uniform(-.80, .80)
            top = .86 * math.sqrt(max(.05, 1 - (x / .98) ** 2)) if name == 'shrubA' else .74 + .12 * rng.random()
            z = -1.02 + (top + 1.0) * rng.random() ** .8 * .82
            s = rng.uniform(1.5, 2.2)
            lean = Euler((rng.uniform(-.5, .5), x * .75 + rng.uniform(-.35, .35), rng.uniform(0, 6)), 'XYZ')
            place(rng.choice(list(leaves.values())), Matrix.Translation((x, rng.uniform(-.3, .3), z)) @ lean.to_matrix().to_4x4() @ Matrix.Diagonal((s, s, s, 1)))
    elif name in ('grass', 'weeds'):
        kinds = load('grass_medium_01', *(f'grass_medium_01_{k}_LOD0' for k in ('mid_a', 'mid_b', 'mid_c', 'tall_a', 'tall_b', 'tall_c', 'large_a', 'large_b')))
        tall = [o for n, o in kinds.items() if 'tall' in n]
        rest = [o for n, o in kinds.items() if 'tall' not in n]
        for i in range(46):
            x = rng.gauss(0, .36)
            s = rng.uniform(3.2, 5.4) * (1 - .45 * abs(x)) * (1.0 if name == 'grass' else 1.12)
            pool = tall if name == 'weeds' and i % 3 else rest + tall
            place(rng.choice(pool), Matrix.Translation((max(-.7, min(.7, x)), rng.uniform(-.25, .25), -1)) @ Matrix.Rotation(rng.uniform(0, 6), 4, 'Z') @ Matrix.Diagonal((s, s, s, 1)))
        if name == 'weeds':
            for i, o in enumerate(flowers(rng) * 5):
                z = rng.uniform(-.15, .72)
                x = rng.gauss(0, .30)
                twig([Vector((x * .5, 0, -1)), Vector((x * .8, 0, (z - 1) / 2)), Vector((x, 0, z))], .006, bark)
                place(o, Matrix.Translation((x, -.1, z)) @ Matrix.Diagonal((1.1, 1.1, 1.1, 1)))
    elif name.startswith('crown'):
        reach, stretch = .30, .92 if name == 'crownA' else 1.05
        crown(rng, green() if name == 'crownA' else small(), bark)
    elif name.startswith('spruce'):
        reach = .20
        kind = 'a' if name == 'spruceA' else 'b'
        whole(load('fir_sapling_medium', f'fir_sapling_medium_{kind}_LOD0')[f'fir_sapling_medium_{kind}_LOD0'], 6 if kind == 'a' else 5, 1.15 if kind == 'a' else 1.05)


# Lay a limb flat into the picture: its longest way up, its face to the camera, its foot at the lower edge.
def fit(limb):
    points = spots_of(limb)
    far = Vector(points[np.argmax((points ** 2).sum(1))]).normalized()
    centred = points - points.mean(0)
    thin = Vector(np.linalg.svd(centred[::7], full_matrices=False)[2][2])
    if thin.z < 0:
        thin = -thin
    up = (far - thin * far.dot(thin)).normalized()
    side = up.cross(-thin)  # x across, z up, and the top of the limb looks at the camera (-Y).
    turn = Matrix((side, -thin, up)).to_4x4()
    laid = np.array(turn.to_3x3()) @ points.T
    x0, x1, z0, z1 = laid[0].min(), laid[0].max(), min(0, laid[2].min()), laid[2].max()
    s = min(1.80 / (x1 - x0), 1.86 / (z1 - z0))  # Needles reach past the wood.
    return Matrix.Translation((-(x0 + x1) / 2 * s, 0, -.985 - z0 * s)) @ Matrix.Diagonal((s, s, s, 1)) @ turn


def render(path):
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    image = bpy.data.images.load(path)
    image.colorspace_settings.name = 'Non-Color'
    data = np.empty(FINE * FINE * 4, np.float32)
    image.pixels.foreach_get(data)
    bpy.data.images.remove(image)
    return data.reshape(FINE, FINE, 4)


def draw(name):
    global scene
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    build(name)
    camera = bpy.data.objects.new('eye', bpy.data.cameras.new('eye'))
    camera.data.type, camera.data.ortho_scale = 'ORTHO', 2
    camera.data.clip_end = 50
    camera.location, camera.rotation_euler = (0, -20, 0), (math.pi / 2, 0, 0)
    scene.collection.objects.link(camera)
    scene.camera = camera
    scene.world = bpy.data.worlds.new('none')
    r = scene.render
    r.engine, r.film_transparent, r.resolution_x, r.resolution_y, r.resolution_percentage = 'CYCLES', True, FINE, FINE, 100
    r.image_settings.file_format, r.image_settings.color_depth, r.image_settings.color_mode = 'OPEN_EXR', '32', 'RGBA'
    r.threads_mode, r.threads = 'FIXED', 3
    scene.view_settings.view_transform = 'Raw' if 'Raw' in [v.name for v in type(scene.view_settings).bl_rna.properties['view_transform'].enum_items] else scene.view_settings.view_transform
    scene.cycles.device, scene.cycles.samples, scene.cycles.use_denoising = 'CPU', 24, False
    scene.cycles.transparent_max_bounces, scene.cycles.max_bounces = 48, 0
    layers = {}
    used = {m for o in scene.objects if hasattr(o.data, 'materials') for m in o.data.materials if m}
    for what in ('color', 'relief', 'open'):
        for m in used:
            paint(m, what)
        layers[what] = render(f'{out}/{name}-{what}.exr')
    np.savez_compressed(f'{out}/{name}.npz', **{k: v.astype(np.float16) for k, v in layers.items()})
    for what in layers:
        os.remove(f'{out}/{name}-{what}.exr')


def halved(a):
    return (a[::2, ::2] + a[1::2, ::2] + a[::2, 1::2] + a[1::2, 1::2]) * .25


# Carry the color of the rim outwards, so that no dark or white line shows where the leaf ends.
def bleed(rgb, alpha, rounds=48):
    known = (alpha > .02).astype(np.float32)
    rgb = rgb * known[..., None]
    for _ in range(rounds):
        total, count = np.zeros_like(rgb), np.zeros_like(known)
        for axis, step in ((0, 1), (0, -1), (1, 1), (1, -1)):
            total += np.roll(rgb, step, axis) * np.roll(known, step, axis)[..., None]
            count += np.roll(known, step, axis)
        fresh = (known == 0) & (count > 0)
        rgb[fresh] = total[fresh] / count[fresh][..., None]
        known[fresh] = 1
    if known.min() == 0:
        rgb[known == 0] = rgb[known > 0].mean(0)
    return rgb


def srgb(x):
    x = np.clip(x, 0, 1)
    return np.where(x <= .0031308, 12.92 * x, 1.055 * x ** (1 / 2.4) - .055)


def save(path, pixels):
    h, w, _ = pixels.shape
    image = bpy.data.images.new('sheet', w, h, alpha=True)
    image.colorspace_settings.name = 'Non-Color'
    image.alpha_mode = 'CHANNEL_PACKED'
    image.pixels.foreach_set(np.clip(pixels, 0, 1).astype(np.float32).ravel())
    image.filepath_raw, image.file_format = path, 'PNG'
    image.save()


def sheet():
    size = CELL * 4
    color, relief = np.zeros((size, size, 4), np.float32), np.zeros((size, size, 4), np.float32)
    for i, name in enumerate(SHEET):
        data = {k: v.astype(np.float32) for k, v in np.load(f'{out}/{name}.npz').items()}
        alpha = np.clip(data['color'][..., 3], 0, 1)
        weight = np.maximum(alpha, 1e-4)[..., None]
        rgb = data['color'][..., :3] / weight * np.minimum(1, alpha[..., None] * 1e3)
        shade = np.clip(data['open'][..., 0] / weight[..., 0], 0, 1)
        n = data['relief'][..., :3] / weight * 2 - 1
        n[..., :2] *= np.where(n[..., 2:] < 0, -1, 1)  # The back of a leaf is lit like its front.
        n[..., 2] = np.maximum(np.abs(n[..., 2]), .25)
        n /= np.linalg.norm(n, axis=-1, keepdims=True)
        rgb, n, shade = (bleed(x, alpha) for x in (rgb, n, shade[..., None]))
        rgb = rgb * (.42 + .58 * shade) * TINT.get(name, (1, 1, 1))
        a = halved(alpha)
        c = halved(rgb)
        m = halved(n)
        m /= np.linalg.norm(m, axis=-1, keepdims=True)
        border = np.zeros_like(a)
        border[3:-3, 3:-3] = 1
        y, x = (3 - i // 4) * CELL, i % 4 * CELL  # Blender keeps the lowest row first.
        color[y:y + CELL, x:x + CELL] = np.dstack([srgb(c), a * border])
        relief[y:y + CELL, x:x + CELL] = np.dstack([m * .5 + .5, np.ones_like(a)])
        print(f'{name}: covers {a.mean():.2f}, color {srgb(c[a > .5].mean(0)) * 255}', flush=True)
    save(f'{out}/Foliage.png', color)
    save(f'{out}/Foliage_Normal.png', relief)


for name in wanted:
    sheet() if name == 'sheet' else draw(name)
