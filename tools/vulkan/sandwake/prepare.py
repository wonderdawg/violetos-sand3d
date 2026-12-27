#!/usr/bin/env python3
"""Make Sandwake's generated sources from the pinned browser reference.

  prepare.py OUT

VIOLET_SANDWAKE names the captured reference folder. OUT gets:
  sand*.c, sand.h  the reference's own WebAssembly module, translated to C (rules, world, sound)
  reference.h      its scene code, with only the pixel-writing functions taken out
  state.h          which module variables the scene code reads
  tall.h           the full-resolution build's source, drawing 72 more rows above its picture (for test.c only)
  demo.h           the part of a recorded session that the timing build plays"""
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess as sp
import sys

HERE = Path(__file__).resolve().parent
KIT = HERE.parent / "game-kit"
SCRATCH = Path(os.environ.get("VIOLET_SCRATCH", Path.home() / ".gemini/antigravity/scratch"))
REFERENCE = Path(os.environ.get("VIOLET_SANDWAKE", SCRATCH / "VioletOS-w4-memory-trial/clock-evidence/arr-sampling/exp-test/claude-launch/ports/sandwake/reference"))
# engine.c and its headers in unity-build order, then the module and its linker map.
SOURCES = ["engine.c", "clock.h", "world.h", "play.h", "rig.h", "light.h", "pigment.h", "ground.h", "stone.h", "figure.h",
           "leviathan.h", "weather.h", "nib.h", "ui.h", "type.h", "letters.h", "loop.h"]
PINNED = "6a5114f205b6d347e72c740688e8583be2bc6bb9e5c2f6753f5ec8a510d06f20"  # sha256 over the hashes of every input below
TALL_PINNED = "27e4eebec540db221d07de6229a5ffd23812855ccda608fc120bf51425011fbb"  # the same for the full-resolution build's source

# Functions whose only job was to write pixels. Each leaves its prototype; scene.c defines the ones still called.
PIXELS = """dotP streak tri quad surface invZ values skinTri skin duneFace slopeTri slipFace underBoot bluffRock crag tube
 figureLight shell puff squall pebbles separation inkContours motes uiIndex point dim glaze ui"""
# The rules and the world run in the translated module.
RULES = """atmosphere spires bake step advance boot size insets status touchMode key move contact pauseGame restart runAgain button start
 trip act missLine enterRide rigLines lowerThumper hitWave leaveBack rideForces tickBeast summon unset scatter weather drape motionRig
 setSun walkable tickLetters"""
# Module variables that belong to drawing or to sound. Everything else is copied to the scene code each frame.
OWN = """__stack_pointer stops alphabet inkRows W H typeMode ca sa seed rng gain pcm aTime windLF airLow airMid airHi gravel swirl amp age echo
 idx delay room clearanceTime clearanceSlope dep pix kind F mid hor cam.0 cam.1 cam.2 paint uiFactor trig osc throwingShade lipX lipZ paleDay
 day clothLux fog highlight sand rock pen scaleInk stoneInk shroud clothLow sandLit sandLee dustHue sandTone rockTone deepRamp crestRamp
 bankX bankZ fracture.displacement bankY cloth A.0 A.1 A.2 axisY.0 axisY.1 axisY.2 BZ.0 BZ.1 BZ.2 origin.0 origin.1 origin.2 gloves
 shoulder body uiStride metres.b hintStart previousHint exitRequested""".split()
WORLD = "reefs isles shade elev solid occluded curve npillars pillars".split()  # change only with a new world


def function(text, name):
    """The span of a top-level definition, and of its body."""
    m = re.search(rf"^(?:static |inline |__attribute__\(\(always_inline\)\) )*[\w*]+ ?\*?{name}\([^;{{]*\)\{{", text, re.M)
    if not m:
        raise SystemExit(f"reference has no function {name}")
    depth, at = 1, m.end()
    while depth:
        depth += {"{": 1, "}": -1}.get(text[at], 0)
        at += 1
    return m.start(), m.end() - 1, at


def swap(text, old, new):
    if text.count(old) != 1:
        raise SystemExit(f"reference changed: {old[:60]!r} found {text.count(old)} times")
    return text.replace(old, new)


def between(text, first, last, new):
    a = text.index(first)
    b = text.index(last, a)
    return text[:a] + new + text[b:]


def scene_code(folder):
    text = (folder / "engine.c").read_text()
    text = swap(text, '#include "sound.h"\n', "")
    for name in SOURCES[1:]:
        text = swap(text, f'#include "{name}"\n', (folder / name).read_text())
    for name in PIXELS.split() + RULES.split():
        start, body, end = function(text, name)
        text = text[:start] + (text[start:body] + ";" if name in PIXELS.split() else "") + text[end:]
    # No picture in memory. A projected point keeps its place in the world as well.
    text = between(text, "static U pix[PIXEL_CAP]", "// Every visible fragment", "")
    text = swap(text, "static B kind[PIXEL_CAP],paint;", "static B paint;")
    text = swap(text, "typedef struct {float x,y,z;} S;", "typedef struct {float x,y,z;V w;} S;")
    text = swap(text, " if(throwingShade)p=onSand(p);\n", "")
    text = swap(text, "hor+(cam.y-p.y)*s,z};\n}", "hor+(cam.y-p.y)*s,z,p};\n}")
    # One interface cell is three pixels at 720 wide: the shipped proportions.
    text = swap(text, "return W>=480&&H>=424&&uiFactor==1?2:1;", "return uiFactor==1?3:1;")
    # The sky is a shader; its colours and the sun's place are still worked out here.
    text = between(text, " int top=clamp(hor+H*.23f,0,H);\n if(!top)return;", " // A setting solar disc", " skyMiddle=middle;\n")
    text = between(text, "  U edge=tint(pen,skyB,.25f);\n", "// Interpolate the material coordinates", "  disc(a.x,a.y,radius,tint(pen,skyB,.25f),tint(sun,highlight,.57f),ss(.12f,.65f,sink));\n }\n}\n")
    # ground() keeps its colour tables, not its triangles.
    text = between(text, " // Keep the 1 m grid around the player", "// Split columns and scree.", "}\n")
    # The broken bank is worked out here and handed over point by point.
    text = swap(text, "row[i]=(Bed){project(v(ix+u,bankY[j][i],iz+w)),edge,stone};", "broken(j*SIDE+i,bankY[j][i],edge,stone,h);")
    text = swap(text, """   if(j&&i){
    slipFace(last[i-1],last[i],row[i]);
    slipFace(row[i],row[i-1],last[i-1]);
   }
""", "")
    text = swap(text, " Bed rows[2][SIDE];\n", "")
    text = swap(text, "  Bed *row=rows[j&1],*last=rows[1-(j&1)];\n  int iz=cz+j/SUBDIV;\n", "")
    text = swap(text, "   int ix=cx+i/SUBDIV,k=(j", "   int k=(j")
    text = swap(text, "static void fracture(int cx,int cz){", "static void broken(int,float,float,float,float);\nstatic void fracture(int cx,int cz){")
    # A wide grain is two of the browser's pixels.
    text = swap(text, "dotP(s.x+1,s.y,s.z,c)", "dotP(s.x+scene_pixel,s.y,s.z,c)")
    text = swap(text, "static void dotP(int x,int y,", "static void dotP(float x,float y,")
    # The distance label is dark or pale by what lies behind it, which only the GPU knows.
    text = between(text, "  int left=clamp(x-measure(m,1)/2", " for(int k=0;k<LAST;k++){\n  diamond(padL+19", "  metresLabel(x,y,m);\n }\n")
    # The camera, without the drawing that followed it.
    text = swap(text, " for(int i=0;i<W*H;i++){dep[i]=999;pix[i]=0x37251b;kind[i]=AIR;}\n", "")
    start = text.index("U *pixels(void){")
    text = text[:start] + "static void camera(void){" + text[text.index("{", start) + 1:text.index(" U simulationSeed=seed;")] + "}\n"
    text = swap(text, '#include <string.h>\n', '#include <string.h>\nstatic U skyMiddle;\n')
    text = swap(text, "static void sky(void){", "static void disc(float,float,float,U,U,float);\nstatic void sky(void){")
    text = swap(text, "static void guide(void){", "static void metresLabel(int,int,const char*);\nstatic void guide(void){")
    return "/* Generated by prepare.py from the pinned reference. */\n" + text


def tall_code(folder):
    """The reference's own renderer, whose camera frames rows 72 to 1599 as before while everything it draws goes on above them."""
    text = (folder / "engine.c").read_text()
    for name in SOURCES[1:] + ["sound.h"]:
        text = swap(text, f'#include "{name}"\n', (folder / name).read_text())
    text = re.sub(r"^(?=(?:U|I|int|void) ?\*?\w+\([^;]*\)\{)", "static ", text, flags=re.M)
    text = swap(text, "for(int i=0;i<W*H;i++){dep[i]=999;", "for(int i=0;i<PIXEL_CAP;i++){dep[i]=999;")
    text = swap(text, " U simulationSeed=seed;", " if(!tall_wanted)return pix;\n hor+=72;H=1600;\n U simulationSeed=seed;")
    text = swap(text, "inkContours();motes();squall();ui();", "inkContours();motes();squall();hor-=72;H=1528;ui();H=1600;")
    # The sky's shades and the storm's depend on the row; above the old picture the sky's go on.
    text = swap(text, "clamp(hor+H*.23f,0,H)", "clamp(hor+1528*.23f,0,H)")
    text = swap(text, "sat(y/maxf(1,hor))", "minf(1,(y-72)/maxf(1,hor-72))")
    text = swap(text, "ss(0,H*.55f,y)", "ss(0,1528*.55f,y-72)")
    # The interface stays where it was; only its dimming covers everything.
    text = swap(text, "return uiFactor==1?y*W+x:uiFactor*(y*uiStride+x);", "return uiFactor==1?(y+72)*W+x:uiFactor*(y*uiStride+x)+72*uiStride;")
    text = swap(text, "k<(uiFactor==1?W*H:uiStride*(H*uiFactor))", "k<PIXEL_CAP")
    return "/* Generated by prepare.py from the full-resolution reference. */\nstatic int tall_wanted;\n" + text


def state_table(linker_map):
    lines = {"COPY": [], "WORLD": []}
    for line in linker_map.read_text().splitlines():
        m = re.match(r"^\s*([0-9a-f]+)\s+[0-9a-f]+\s+([0-9a-f]+)\s+([A-Za-z_][\w.]*)$", line)
        if not m or m[3] in OWN or not int(m[1], 16):
            continue
        at, size, name = int(m[1], 16), int(m[2], 16), m[3]
        field = re.fullmatch(r"(\w+)\.(\d)", name)
        if field:
            lines["COPY"].append(f"FIELD({field[1]}, {field[2]}, {at})")
        else:
            lines["WORLD" if name in WORLD else "COPY"].append(f"{'FLAG' if size == 1 else 'COPY'}({name}, {at}, {size})")
    seed_at = next(x.split(", ")[1] for x in lines["COPY"] if x.startswith("COPY(routeSeed,"))
    random_at = re.search(r"^\s*([0-9a-f]+)\s+[0-9a-f]+\s+4\s+seed$", linker_map.read_text(), re.M)
    return f"#define SAND_WORLD_SEED {seed_at}\n#define SAND_RANDOM {int(random_at[1], 16)}\n" + "".join(f"#define SAND_{k} \\\n  " + " \\\n  ".join(v) + "\n" for k, v in lines.items())


def unaligned(out):
    """WebAssembly may read and write at any address; C may not through a plain pointer. Say so in the pointer's type."""
    kinds = "float double uint16_t uint32_t uint64_t".split()
    header = out / "sand_internal.h"  # it holds the short functions
    for path in [header, *out.glob("sand_[0-9]*.c")]:
        text = re.sub(rf"\*\((const )?({'|'.join(kinds)}) \*\)\(m \+", r"*(\1any_\2 *)(m +", path.read_text())
        path.write_text(text)
    types = "".join(f"typedef {k} any_{k} __attribute__((aligned(1), may_alias));\n" for k in kinds)
    text = header.read_text()
    last = text.rindex("#include")
    end = text.index("\n", last) + 1
    header.write_text(text[:end] + types + text[end:])


def bake_apart(out):
    """bake() makes a new world: half a second on the phone. It gets a name of its own, and sim.c takes its place for the module's
    calls, so that the next world can be made ahead of time. Its one call of `world % 997 * 2.321f` finds it."""
    found = []
    for path in out.glob("sand_[0-9]*.c"):
        for part in re.finditer(r"^void (f\d+)\(uint8_t \*restrict m, uint32_t l0\) \{$.*?^\}$", path.read_text(), re.M | re.S):
            if "0x1.2916880000000p+1f" in part[0]:
                found.append((path, part[1]))
    if len(found) != 1:
        raise SystemExit(f"bake() found {len(found)} times")
    path, name = found[0]
    path.write_text(swap(path.read_text(), f"void {name}(uint8_t *restrict m, uint32_t l0) {{", "void sand_bake(uint8_t *restrict m, uint32_t l0) {"))
    header = out / "sand.h"
    header.write_text(header.read_text() + f"void sand_bake(uint8_t *m, uint32_t world); /* the module calls {name}, which sim.c has */\n#define SAND_BAKE {name}\n")


def put(path, text):
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


DEMO_FROM, DEMO_TO = 1381, 3900


def demo(folder):
    events = json.loads((folder / "crossing.json").read_text())["events"]
    kinds = dict(down=1, move=2, up=3)
    rows = [f"  {{{e['frame']}, {kinds[e['type']]}, {e['id']}, {float(e['x'] * 2)!r}f, {float(e['y'] * 2)!r}f}},\n" for e in events if e["frame"] <= DEMO_TO]
    return (f"enum {{ DEMO_FROM = {DEMO_FROM}, DEMO_TO = {DEMO_TO}, DEMO_EVENTS = {len(rows)} }};\n#define DEMO_EVENTS DEMO_EVENTS\n"
            "static const struct { int frame, type, code; float x, y; } demo[] = {\n" + "".join(rows) + "};\n")


def main():
    out = Path(sys.argv[1])
    module, linker_map = REFERENCE / "build/original.wasm", REFERENCE / "build/map.txt"
    inputs = [REFERENCE / "source" / n for n in SOURCES] + [module, linker_map]
    digest = hashlib.sha256(b"".join(hashlib.sha256(p.read_bytes()).digest() for p in inputs)).hexdigest()
    if digest != PINNED:
        raise SystemExit(f"the reference is not the pinned one: {digest}")
    stamp, key = out / "module.txt", hashlib.sha256(module.read_bytes() + (KIT / "wasm/wasm2c.py").read_bytes() + Path(__file__).read_bytes()).hexdigest()
    if not stamp.exists() or stamp.read_text() != key:
        sp.run([sys.executable, KIT / "wasm/wasm2c.py", module, out, "sand", "4"], check=True)
        unaligned(out)
        bake_apart(out)
        stamp.write_text(key)
    put(out / "reference.h", scene_code(REFERENCE / "source"))
    full = REFERENCE / "fullres/src"
    digest = hashlib.sha256(b"".join(hashlib.sha256((full / n).read_bytes()).digest() for n in SOURCES + ["sound.h"])).hexdigest()
    if digest != TALL_PINNED:
        raise SystemExit(f"the full-resolution reference is not the pinned one: {digest}")
    put(out / "tall.h", tall_code(full))
    put(out / "demo.h", demo(REFERENCE / "harness/input"))
    put(out / "state.h", "/* Generated by prepare.py: module variables the scene code reads. */\n" + state_table(linker_map))


if __name__ == "__main__":
    main()
