"""Validate normalized plan geometry and write the native renderer's box scene."""

import json
import math
import re

# These IDs follow the native renderer's material enumeration.
CREAM, CAP, OAK, DARK_OAK, CARPET, HALL, TILE, WHITE, FABRIC, LIGHT_FABRIC, DARK, METAL, GLASS, SCREEN, SLAB, GROUND = range(16)

LIMITS = {"footprint": 32, "walls": 240, "openings": 160,
          "zones": 96, "furniture": 220, "stairs": 16}
FINISHES = {"office": CARPET, "wet": TILE, "hall": HALL, "other": HALL}
FURNITURE = {"desk", "table", "chair", "cabinet", "sofa", "fixture", "workstation"}
SIDES = {"N", "E", "S", "W", "I"}


class OpeningError(ValueError):
    """An opening cannot be assigned to its drawn wall."""


def load_object(path):
    with path.open(encoding="utf-8") as file:
        raw = file.read(262145)
    if len(raw) > 262144:
        raise ValueError("结构数据过长")
    raw = raw.strip()
    if raw.startswith("```") and raw.endswith("```"):
        raw = raw.partition("\n")[2][:-3].strip()
    try:
        value = json.loads(raw)
    except json.JSONDecodeError:
        blocks = re.findall(r"^```json[ \t]*\r?\n(.*?)^```[ \t]*$", raw, re.I | re.M | re.S)
        if len(blocks) != 1:
            raise ValueError("AI 没有返回有效的 JSON 几何数据") from None
        value = json.loads(blocks[0])
    if not isinstance(value, dict):
        raise ValueError("模型必须返回一个 JSON 对象")
    return value


def number(value, low, high):
    if type(value) not in (int, float) or not math.isfinite(value) or not low <= value <= high:
        raise ValueError("模型中有超出范围的数值")
    return float(value)


def records(model, name):
    values = model.get(name, [])
    if not isinstance(values, list) or len(values) > LIMITS[name]:
        raise ValueError(f"{name} 的格式或数量无效")
    return values


def field(record, name):
    if not isinstance(record, dict) or name not in record:
        raise ValueError(f"缺少模型字段 {name}")
    return record[name]


def rect(value):
    if not isinstance(value, list) or len(value) != 4:
        raise ValueError("矩形需要四个坐标")
    x0, y0, x1, y1 = map(lambda item: number(item, 0, 1000), value)
    if x0 >= x1 or y0 >= y1:
        raise ValueError("矩形坐标顺序无效")
    return x0, y0, x1, y1


def area(bounds):
    x0, y0, x1, y1 = bounds
    return max(0, x1 - x0) * max(0, y1 - y0)


def intersection(a, b):
    return max(a[0], b[0]), max(a[1], b[1]), min(a[2], b[2]), min(a[3], b[3])


def locate_opening(item, walls, sx, sy):
    """Snap an opening strip to the wall that contains its drawn jambs."""
    if "rect" not in item:
        index, span = item.get("wall"), item.get("span")
        if isinstance(index, str) and re.fullmatch(r"[0-9]{1,3}", index):
            index = int(index)
        if type(index) is not int or not 0 <= index < len(walls) or not isinstance(span, list) or len(span) != 2:
            raise OpeningError("门窗缺少图上坐标或有效的墙体编号")
        bounds, _, horizontal = walls[index]
        axis = 0 if horizontal else 1
        start, end = (number(v, bounds[axis], bounds[axis+2]) for v in span)
        return index, start, end

    opening = rect(item["rect"])
    sizes = ((opening[2]-opening[0])*sx, (opening[3]-opening[1])*sy)
    candidates = []
    for index, (wall, _, horizontal) in enumerate(walls):
        axis, cross = (0, 1) if horizontal else (1, 0)
        if sizes[axis] * 1.35 < sizes[cross]:
            continue
        start, end = max(opening[axis], wall[axis]), min(opening[axis+2], wall[axis+2])
        length = opening[axis+2]-opening[axis]
        if end-start < length*.85:
            continue
        cross_scale = sy if horizontal else sx
        distance = abs((opening[cross]+opening[cross+2]) - (wall[cross]+wall[cross+2])) * cross_scale/2
        wall_width = (wall[cross+2]-wall[cross])*cross_scale
        if distance > wall_width/2+4:
            continue
        missing = (length-(end-start)) * (sx if horizontal else sy)
        candidates.append((distance + missing, index, start, end))
    candidates.sort()
    if not candidates or (len(candidates) > 1 and candidates[1][0]-candidates[0][0] < 1.5):
        raise OpeningError("门窗坐标无法唯一匹配到墙体")
    _, index, start, end = candidates[0]
    return index, start, end


def prepare_scene(model, size, output):
    footprints = [rect(item) for item in records(model, "footprint")]
    if not footprints or any(area(intersection(a, b)) > 0 for i, a in enumerate(footprints) for b in footprints[:i]):
        raise ValueError("建筑轮廓为空或重叠")
    xmin, ymin = (min(value[i] for value in footprints) for i in (0, 1))
    xmax, ymax = (max(value[i] for value in footprints) for i in (2, 3))
    width, height = size
    scale = min(980 / ((xmax - xmin) * width), 980 / ((ymax - ymin) * height))
    sx, sy = width * scale, height * scale

    def world(bounds):
        x0, y0, x1, y1 = bounds
        return (x0-xmin)*sx, (y0-ymin)*sy, (x1-xmin)*sx, (y1-ymin)*sy

    def inside(bounds):
        expected = area(bounds)
        covered = sum(area(intersection(bounds, outline)) for outline in footprints)
        if covered + expected * .002 + 1 < expected:
            raise ValueError("模型中有构件超出建筑轮廓")
        return world(bounds)

    boxes = []

    def box(bounds, low, high, material):
        x0, y0, x1, y1 = bounds
        if x1-x0 > .015 and y1-y0 > .015 and high-low > .015:
            boxes.append((x0, y0, low, x1, y1, high, material))

    for bounds in footprints:
        box(world(bounds), -27, -4, SLAB)
        box(world(bounds), -4, 0, HALL)

    walls = []
    for item in records(model, "walls"):
        bounds = rect(field(item, "rect"))
        side = field(item, "side")
        if not isinstance(side, str) or side not in SIDES:
            raise ValueError("墙体方向无效")
        x0, y0, x1, y1 = inside(bounds)
        horizontal = x1-x0 >= y1-y0
        if (horizontal and side in ("E", "W")) or (not horizontal and side in ("N", "S")):
            raise ValueError("外墙方向与平面位置不符")
        if min(x1-x0, y1-y0) > 42:
            raise ValueError("墙体过厚，请核对图纸结构")
        walls.append((bounds, side, horizontal))
    if not walls or not any(side != "I" for _, side, _ in walls):
        raise ValueError("未识别到外墙")

    openings = [[] for _ in walls]
    for item in records(model, "openings"):
        kind = field(item, "kind")
        try:
            index, start, end = locate_opening(item, walls, sx, sy)
        except ValueError as error:
            raise OpeningError(str(error)) from error
        _, _, horizontal = walls[index]
        if start >= end or kind not in ("window", "door", "passage"):
            raise OpeningError("门窗类型或开口范围无效")
        hinge, opens = item.get("hinge"), item.get("opens")
        if hinge is not None or opens is not None:
            if kind != "door" or hinge not in ("start", "end") or opens not in (
                ("N", "S") if horizontal else ("W", "E")
            ):
                raise OpeningError("门轴或开门方向无效")
        openings[index].append((start, end, kind, hinge, opens))

    for (bounds, side, horizontal), entries in zip(walls, openings):
        ax = 0 if horizontal else 1
        low, high = bounds[ax], bounds[ax+2]
        wall_height = 54 if side == "I" else 82

        def segment(start, end, z0, z1, material):
            x0, y0, x1, y1 = bounds
            partial = (start,y0,end,y1) if horizontal else (x0,start,x1,end)
            box(world(partial), z0, z1, material)

        cursor = low
        for start, end, kind, hinge, opens in sorted(entries, key=lambda entry: entry[0]):
            if start < cursor:
                raise OpeningError("同一墙体上的门窗开口重叠")
            if side in ("S", "E"):
                if kind == "window":
                    segment(start, end, .05, .6, METAL)
            else:
                segment(cursor, start, 0, wall_height-1.2, CREAM)
                segment(cursor, start, wall_height-1.2, wall_height, CAP)
                if kind == "window":
                    sill, head = wall_height*.31, wall_height*.91
                    segment(start, end, 0, sill, CREAM)
                    segment(start, end, sill, sill+1.4, METAL)
                    segment(start, end, sill+1.4, head, GLASS)
                    segment(start, end, head, wall_height, CREAM)
                    for post in (start, (start+end)*.5, end):
                        segment(max(start,post-.7), min(end,post+.7), sill, head, METAL)
                elif kind == "door" and side == "I" and hinge:
                    x0, y0, x1, y1 = world(bounds)
                    position = start if hinge == "start" else end
                    length = min(42, (end-start)*(sx if horizontal else sy))
                    if horizontal:
                        x = (position-xmin)*sx
                        door = (x-.8, y0-length, x+.8, y0) if opens == "N" else (x-.8, y1, x+.8, y1+length)
                    else:
                        y = (position-ymin)*sy
                        door = (x0-length, y-.8, x0, y+.8) if opens == "W" else (x1, y-.8, x1+length, y+.8)
                    box(door, .2, 40, OAK)
            cursor = end
        if side not in ("S", "E"):
            segment(cursor, high, 0, wall_height-1.2, CREAM)
            segment(cursor, high, wall_height-1.2, wall_height, CAP)

    lamps = []
    for item in records(model, "zones"):
        x0, y0, x1, y1 = inside(rect(field(item, "rect")))
        use = field(item, "kind")
        if not isinstance(use, str) or use not in FINISHES:
            raise ValueError("区域用途无效")
        box((x0,y0,x1,y1), 0, .16, FINISHES[use])
        if len(lamps) < 24:
            lamps.append(((x0+x1)/2, (y0+y1)/2, 98, .32, min(190, max(46, (x1-x0+y1-y0)*.29))))

    for item in records(model, "furniture"):
        x0, y0, x1, y1 = inside(rect(field(item, "rect")))
        kind = field(item, "kind")
        if not isinstance(kind, str) or kind not in FURNITURE:
            raise ValueError("家具类型无效")
        bounds = (x0,y0,x1,y1)
        if kind in ("desk", "table", "workstation"):
            for x in (x0+3, x1-3):
                for y in (y0+3, y1-3):
                    if x0+1.5 < x < x1-1.5 and y0+1.5 < y < y1-1.5:
                        box((x-1.3,y-1.3,x+1.3,y+1.3), .2, 28, DARK_OAK)
            box(bounds, 28, 31.4, OAK)
            if kind == "workstation":
                x = (x0+x1)/2
                box((x-1,y0+1,x+1,y1-1), 31.4, 43, LIGHT_FABRIC)
        elif kind == "chair":
            box(bounds, 13, 17, LIGHT_FABRIC)
            box((x0,y0,x1,min(y0+2.8,y1)), 17, 30, FABRIC)
            dx, dy = (x1-x0)*.28, (y1-y0)*.28
            box((x0+dx,y0+dy,x1-dx,y1-dy), .2, 13, DARK)
        elif kind == "sofa":
            box(bounds, 1, 18, LIGHT_FABRIC)
            box((x0,y0,x1,min(y0+6,y1)), 18, 32, FABRIC)
        else:
            box(bounds, .2, 34, OAK if kind == "cabinet" else WHITE)

    for item in records(model, "stairs"):
        x0, y0, x1, y1 = inside(rect(field(item, "rect")))
        direction = field(item, "up")
        n = field(item, "steps")
        if direction not in ("N","E","S","W") or type(n) is not int or not 2 <= n <= 30:
            raise ValueError("楼梯方向或踏步数量无效")
        horizontal = direction in ("E","W")
        start, length = (x0,x1-x0) if horizontal else (y0,y1-y0)
        for i in range(n):
            j = n-i-1 if direction in ("N","W") else i
            a, b = start + j*length/n, start + (j+1)*length/n
            box((a,y0,b,y1) if horizontal else (x0,a,x1,b), 0, (i+1)*39/n, OAK)

    fw, fh = (xmax-xmin)*sx, (ymax-ymin)*sy
    if not lamps:
        lamps.append((fw/2, fh/2, 110, .32, min(245, (fw+fh)*.28)))
    view_width = max(.708*(fw+fh), (.455*(fw+fh)+.767*109)*1840/1250)*1.14
    with output.open("w", encoding="ascii") as file:
        print(fw/2, fh/2, 28, view_width, len(boxes), len(lamps), file=file)
        for record in boxes + lamps:
            print(*record, file=file)


def appearance(model):
    return [
        number(field(model, "exposure"), -.10, .10),
        number(field(model, "contrast"), .85, 1.2),
        number(field(model, "saturation"), .75, 1.25),
        number(field(model, "warmth"), -.08, .08),
    ]
