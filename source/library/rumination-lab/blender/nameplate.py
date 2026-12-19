# Renders a pedal's name burnt into a wooden plaque. The look is in nameplate.json. From the top
# of the repo:
#
#   A pedal's own, from its page, which has <img src="./assets/nameplate.png" alt="Its Name">:
#     blender --background --python-exit-code 1 --python source/library/rumination-lab/blender/nameplate.py -- --page source/capsules/<name>/ui/index.html
#
#   The same for any name, to try one:  -- --text "Canon" --out Builds/nameplate-test.png
#   The bare plaque in page/parts/, which lab.css writes on when a page has no picture:  -- --blank
#
# It is apart from build_library.py because that re-renders every picture when its script or
# theme.json changes. Sizes in nameplate.json are page pixels; one unit here is 100 of them.
import argparse, html, json, math, os, random, re, sys
import bpy
import numpy as np

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import build_library as lib

MARGIN = 0.02        # clear space round the plaque
NAIL_INSET = 0.11    # from each end to its nail
TEXT_INSET = 0.25    # from each end to the name
BLANK_WIDTH = 2.4    # lab.css stretches its middle to fit the name
MAP_SCALE, PICTURE_SCALE = 12, 4   # picture pixels to a page pixel


def parse_args():
    p = argparse.ArgumentParser()
    p.add_argument("--page", default="")
    p.add_argument("--blank", action="store_true")
    p.add_argument("--text", default="")
    p.add_argument("--out", default="")
    args = p.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    if args.page:
        tags = re.findall(r"<img\b[^>]*>", open(args.page, encoding="utf-8").read())
        tag = next((t for t in tags if "nameplate.png" in t), "")
        src, alt = re.search(r'src="([^"]+)"', tag), re.search(r'alt="([^"]+)"', tag)
        if not (src and alt):
            p.error(args.page + ' has no <img src="./assets/nameplate.png" alt="Its Name">')
        args.text, args.out = html.unescape(alt[1]), os.path.join(os.path.dirname(args.page), src[1])
    elif args.blank:
        args.text, args.out = "", os.path.join(lib.PARTS, "nameplate_blank.png")
    elif not (args.text and args.out):
        p.error("say what to render: --page <index.html>, --blank, or --text and --out")
    return args


def frame(scene, width, height, scale):
    scene.render.resolution_x, scene.render.resolution_y = round(width * 100 * scale), round(height * 100 * scale)
    scene.camera.data.ortho_scale = max(width, height)


def letters(look, words):
    # The name, flat, centred on 0, 0. Returns its width.
    bpy.ops.object.text_add(location=(0, 0, 0))
    obj = bpy.context.active_object
    path = next((f for f in look["fonts"] if os.path.exists(f)), None)
    print("[font]", path or "Blender's own: none of those in nameplate.json is here")
    if path:
        obj.data.font = bpy.data.fonts.load(path)
    obj.data.body = "H"
    obj.data.size = 1.0
    bpy.context.view_layer.update()
    capital = look["letter_height"] / 100
    obj.data.size = capital / obj.dimensions.y
    obj.data.space_character = look["letter_spacing"]
    obj.data.body = words.upper()
    bpy.context.view_layer.update()
    xs = [corner[0] for corner in obj.bound_box]
    obj.location = (-(min(xs) + max(xs)) / 2, -capital / 2, 0)
    return max(xs) - min(xs)


def blurred(values, radius):
    # Gaussian, radius in units.
    sigma = radius * 100 * MAP_SCALE
    down, across = np.fft.fftfreq(values.shape[0])[:, None], np.fft.rfftfreq(values.shape[1])[None, :]
    soft = np.exp(-2 * (math.pi * sigma) ** 2 * (down ** 2 + across ** 2))
    return np.clip(np.fft.irfft2(np.fft.rfft2(values) * soft, s=values.shape), 0, 1)


def stray_marks(look, words, name, x, y, width, height):
    # Where the poker slipped or rested: dabs, short slips and light touches round the name, clear
    # of the letters and nails. Each name has its own, the same every time; mark_seed changes them.
    dice = random.Random(f"{words.upper()} {look['mark_seed']}")
    marks, near = np.zeros_like(name), blurred(name, 0.014)
    reach_x, reach_y = width / 2 - TEXT_INSET + 0.09, height / 2 - 0.025
    rows, columns = name.shape

    def clear(px, py):
        if abs(px) > width / 2 - 0.03 or abs(py) > height / 2 - 0.02:
            return False
        if math.hypot(abs(px) - (width / 2 - NAIL_INSET), py) < 0.05:
            return False
        column = int((px / (width + 2 * MARGIN) + 0.5) * columns)
        row = int((py / (height + 2 * MARGIN) + 0.5) * rows)
        return near[row, column] < 0.04

    made = 0
    for _ in range(2000):
        if made >= look["marks"]:
            break
        px, py = dice.uniform(-reach_x, reach_x), dice.uniform(-reach_y, reach_y)
        kind = dice.choices(("dab", "slip", "touch"), (5, 3, 3))[0]
        size = dice.uniform(0.005, 0.011) if kind == "dab" else dice.uniform(0.0025, 0.0045) if kind == "slip" else dice.uniform(0.006, 0.012)
        long = dice.uniform(0.03, 0.08) if kind == "slip" else dice.uniform(0.0, 0.008)
        heat = dice.uniform(0.25, 0.45) if kind == "touch" else dice.uniform(0.8, 1.0)
        turn = math.radians(dice.uniform(-35, 35))
        dx, dy = long * math.cos(turn), long * math.sin(turn)
        if not all(clear(px + dx * k / 4, py + dy * k / 4) for k in range(5)):
            continue
        along = np.clip(((x - px) * dx + (y - py) * dy) / max(long * long, 1e-9), 0, 1)
        away = np.hypot(x - px - along * dx, y - py - along * dy)
        # A slip thins out and cools as the poker lifts.
        lift = 1 - 0.7 * along if kind == "slip" else 1.0
        marks = np.maximum(marks, heat * lift * np.clip((size * lift - away) / 0.003 + 0.5, 0, 1))
        made += 1
    return marks


def burn_map(scene, look, words, path):
    # Red is where the iron touched, green the scorch round that and at the plaque's edge, blue the
    # letters grown by a line's width: the hard black edge that keeps them sharp on the page.
    lib.new_scene(scene, 1.0, fill=False)
    width = math.ceil((letters(look, words) + 2 * TEXT_INSET) * 100) / 100 if words else BLANK_WIDTH
    height = look["height"] / 100
    full, tall = width + 2 * MARGIN, height + 2 * MARGIN
    if words:
        frame(scene, full, tall, MAP_SCALE)
        scene.render.filepath = path
        bpy.ops.render.render(write_still=True)
        name = lib.read_rgba(path)[:, :, 3]
    else:
        name = np.zeros((round(tall * 100 * MAP_SCALE), round(full * 100 * MAP_SCALE)), dtype=np.float32)

    rows, columns = name.shape
    x = (((np.arange(columns) + 0.5) / columns - 0.5) * full)[None, :]
    y = (((np.arange(rows) + 0.5) / rows - 0.5) * tall)[:, None]
    to_edge = np.maximum(np.minimum(width / 2 - np.abs(x), height / 2 - np.abs(y)), 0)
    marks = stray_marks(look, words, name, x, y, width, height) if words else name
    pixels = np.ones((rows, columns, 4), dtype=np.float32)
    pixels[:, :, 0] = blurred(np.maximum(name, marks), 0.0008)
    reach = look["scorch_reach"] / 100
    grown, out = name, look["line_width"] * MAP_SCALE
    for k in range(32):
        a = math.tau * k / 32
        grown = np.maximum(grown, np.roll(name, (round(out * math.sin(a)), round(out * math.cos(a))), (0, 1)))
    line = blurred(grown, 0.0008)
    scorch = np.zeros_like(name)
    for what, amount in ((name, look["scorch_amount"]), (marks, look["mark_scorch"])):
        scorch = np.maximum(scorch, amount * (1 - np.exp(-2.5 * blurred(what, reach / 3) - 2.2 * blurred(what, reach))))
    singed = look["edge_scorch"] * np.exp(-to_edge * 100 / look["edge_reach"])
    pixels[:, :, 1] = np.maximum(scorch * (1 - line), singed)
    pixels[:, :, 2] = line
    lib.write_rgba(path, pixels)
    return width, height


def burnt_wood(look, path, full, tall):
    # The library's wood in this plaque's colours, with the burn laid over it.
    mat = lib.walnut(look["wood"])
    n = lib.Nodes.__new__(lib.Nodes)
    n.mat, n.tree = mat, mat.node_tree
    shader = next(node for node in n.tree.nodes if node.type == "BSDF_PRINCIPLED")
    wood, rough, normal = (shader.inputs[k].links[0].from_socket for k in ("Base Color", "Roughness", "Normal"))

    place = n.add("ShaderNodeNewGeometry").outputs["Position"]
    # The iron's edge wanders: the burn is looked up a little off from where it is.
    wander = n.add("ShaderNodeTexNoise", {"Vector": place, "Scale": 28.0, "Detail": 4.0, "Roughness": 0.6}).outputs["Color"]
    off = n.add("ShaderNodeVectorMath", {0: wander, 1: (0.5, 0.5, 0.5)}, operation="SUBTRACT").outputs["Vector"]
    off = n.add("ShaderNodeVectorMath", {0: off, 1: (look["raggedness"] / 25,) * 3}, operation="MULTIPLY").outputs["Vector"]
    moved = n.add("ShaderNodeVectorMath", {0: place, 1: off}, operation="ADD").outputs["Vector"]
    spot = n.add("ShaderNodeMapping", {"Vector": moved, "Scale": (1 / full, 1 / tall, 1), "Location": (0.5, 0.5, 0)}).outputs["Vector"]
    picture = bpy.data.images.load(path, check_existing=False)
    picture.colorspace_settings.name = "Non-Color"
    texture = n.add("ShaderNodeTexImage", {"Vector": spot}, image=picture, interpolation="Cubic", extension="EXTEND")
    burn = n.add("ShaderNodeSeparateColor", {"Color": texture.outputs["Color"]}).outputs

    # Heat doesn't spread evenly, and runs a little along the grain.
    uneven = n.span(n.noise(n.stretch(place, (14, 34, 1)), 1.0, 5.0, 0.65), 0.32, 0.68, 0.45, 1.15)
    crust = n.noise(place, 70.0, 4.0, 0.7)
    # Toasted at the outside, darker towards the iron, then charred where it touched.
    toast, scorch, char = (lib.srgb(look[k]) for k in ("toast", "scorch", "char"))
    heat = n.maths("MULTIPLY", burn["Green"], uneven)
    colour = n.blend(n.span(heat, 0.05, 0.60), wood, toast)
    colour = n.blend(n.span(heat, 0.45, 1.0, 0.0, 0.9), colour, scorch)
    colour = n.blend(burn["Blue"], colour, lib.srgb(look["line"]))
    # Lighter where the iron didn't press as hard.
    pressed = n.span(n.noise(place, 16.0, 3.0), 0.35, 0.55, look["evenness"], 1.0)
    colour = n.blend(n.maths("MULTIPLY", burn["Red"], pressed), colour, n.blend(n.span(crust, 0.45, 0.75), char, [c * 1.6 for c in char[:3]] + [1]))

    sunk = n.maths("MULTIPLY", burn["Red"], n.span(crust, 0.2, 0.8, -1.1, -0.8))
    n.tree.links.new(colour, shader.inputs["Base Color"])
    # Burnt wood doesn't shine, so the black stays black.
    black = n.maths("MAXIMUM", burn["Red"], burn["Blue"])
    n.tree.links.new(n.maths("ADD", rough, n.maths("MULTIPLY", black, 0.4)), shader.inputs["Roughness"])
    n.tree.links.new(n.maths("MULTIPLY", n.maths("SUBTRACT", 1.0, black), shader.inputs["Specular IOR Level"].default_value), shader.inputs["Specular IOR Level"])
    n.tree.links.new(n.bump(sunk, 1.0, look["burn_depth"], normal), shader.inputs["Normal"])
    return mat


def main():
    args = parse_args()
    look = json.load(open(os.path.join(HERE, "nameplate.json")))
    render = json.load(open(os.path.join(HERE, "theme.json")))["render"]
    os.makedirs(os.path.join(HERE, ".cache"), exist_ok=True)
    out = os.path.abspath(args.out)
    os.makedirs(os.path.dirname(out), exist_ok=True)
    scene = bpy.context.scene

    lib.configure(scene, {**render, "samples": 32, "denoise": False})
    burn = os.path.join(HERE, ".cache", "nameplate_burn.png")
    width, height = burn_map(scene, look, args.text, burn)

    lib.configure(scene, render)
    full, tall = width + 2 * MARGIN, height + 2 * MARGIN
    lib.new_scene(scene, 1.0, sun=2.75, sky=0.55, fill=False)
    frame(scene, full, tall, PICTURE_SCALE)
    lib.slab(0, 0, width, height, 0, 0.08, burnt_wood(look, burn, full, tall), 0.035, 0.014)
    nail = lib.metal(look["nail"], 0.42, aged=0.5)
    for side in (-1, 1):
        lib.disc(0.026, 0.07, 0.096, nail, 0.008, top_radius=0.018, sides=48, at=(side * (width / 2 - NAIL_INSET), 0))
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)
    print("[built]", out)


if __name__ == "__main__":
    main()
