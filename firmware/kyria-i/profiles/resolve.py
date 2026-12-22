"""Build-time domain rules. No hardware, UI or file dependencies."""
import re

# Slots 0..11 are plain joystick buttons. The two trigger actions also
# drive their own click, reserving buttons 5 and 6 when enabled.
AXES = ("x-", "x+", "y-", "y+", "cx-", "cx+", "cy-", "cy+",
        "mod_x", "mod_y", "left_trigger", "right_trigger", "light", "mid")
MAGNITUDES = ("x", "y", "mod_x_x", "mod_x_y", "mod_y_x", "mod_y_y", "both_x", "both_y")
POLICY = {*MAGNITUDES, "reactivate", "press_ms", "release_ms", "light", "mid"}
FIELDS = {"positions", "outputs", "behavior", "exceptions", "labels"}


def require(ok, why):
    if not ok:
        raise ValueError(why)


def unique(pairs):
    result = {}
    for key, item in pairs:
        require(key not in result, f"duplicate field {key}")
        result[key] = item
    return result


def number(v, lo, hi, key):
    require(type(v) is int and lo <= v <= hi, f"{key} must be {lo}..{hi}")
    return v


def position(v):
    require(type(v) is list and len(v) == 2, f"bad position {v}")
    r, c = number(v[0], 0, 7, "row"), number(v[1], 0, 6, "column")
    require(0x3f7f7e7e & (1 << (8*(r % 4)+c)), f"unused position {v}")
    return r, c


def check_policy(b, exceptions):
    require(set(b) == POLICY, f"missing or unknown behaviors {sorted(set(b) ^ POLICY)}")
    require(type(b["reactivate"]) is bool, "reactivate must be boolean")
    for key in MAGNITUDES:
        number(b[key], 0, 127, key)
    for key in ("press_ms", "release_ms"):
        number(b[key], 1, 20, key)
    number(b["light"], 0, 126, "light")
    number(b["mid"], b["light"]+1, 126, "mid")
    require(len(exceptions) <= 8, "at most eight switch exceptions")
    for k, value in exceptions.items():
        require(re.fullmatch("[0-7],[0-6]", k), f"bad switch {k}")
        position([int(x) for x in k.split(",")])
        number(value, 1, 20, k)


def check_bindings(roles):
    used, outputs = {}, {}
    for name, role in sorted(roles.items()):
        require(re.fullmatch("[a-z][a-z0-9_]*", name), f"bad role {name}")
        require(type(role) is dict and set(role) == {"position", "output"}, f"bad role fields {name}")
        pos, out = role["position"], role["output"]
        if pos is not None:
            pos = position(pos)
        if out is not None and out not in AXES:
            number(out, 0, 11, name + " output")
        if pos is None or out is None:
            continue
        require(pos not in used, f"{name} collides with {used.get(pos)} at {pos}")
        used[pos] = name
        claims = [out]
        if out in ("left_trigger", "right_trigger"):
            claims.append(5 if out == "left_trigger" else 6)
        for k in claims:
            require(k not in outputs, f"{name} conflicts with {outputs.get(k)} on output {k}")
            outputs[k] = name


def resolve(master, game):
    require(type(game) is dict and {"schema", "id", "name"} <= set(game) <=
            {"schema", "id", "name"} | FIELDS, "invalid game fields")
    number(game["schema"], 1, 1, "game schema")
    number(game["id"], 1, 65535, "game id")
    name = game["name"]
    require(type(name) is str and re.fullmatch("[A-Za-z0-9][A-Za-z0-9 _-]{0,18}", name),
            "use a short ASCII display name")
    roles = {k: dict(r) for k, r in master["roles"].items()}
    for group in FIELDS:
        values = game.get(group, {})
        require(type(values) is dict, f"bad {group}")
        if group in ("positions", "outputs", "labels"):
            for key, value in values.items():
                require(key in roles, f"unknown role {key}")
                if group == "labels":
                    require(type(value) is str and re.fullmatch("[A-Za-z0-9 _+-]{1,32}", value),
                            f"bad label for {key}")
                else:
                    roles[key][group[:-1]] = value
    b = {**master["behavior"], **game.get("behavior", {})}
    exceptions = dict(master["exceptions"])
    for key, value in game.get("exceptions", {}).items():
        if value is None:
            require(re.fullmatch("[0-7],[0-6]", key), f"bad switch {key}")
            position([int(x) for x in key.split(",")])
            exceptions.pop(key, None)
        else:
            exceptions[key] = value
    check_policy(b, exceptions)
    check_bindings(roles)
    return dict(id=game["id"], name=name, roles=roles, behavior=b, exceptions=exceptions,
                labels=game.get("labels", {}))


def catalog(master, games):
    require(type(master) is dict and set(master) == {"schema","roles","behavior","exceptions","default_game"},
            "invalid master fields")
    number(master["schema"], 1, 1, "master schema")
    number(master["default_game"], 1, 65535, "default_game")
    require(all(type(master[k]) is dict for k in ("roles","behavior","exceptions"))
            and master["roles"], "empty or malformed master")
    check_bindings(master["roles"])
    check_policy(master["behavior"], master["exceptions"])
    ids, names, results = set(), set(), []
    for file, game in games.items():
        try:
            item = resolve(master, game)
            require(item["id"] not in ids, f"duplicate id {item['id']}")
            require(item["name"].lower() not in names, f"duplicate name {item['name']}")
        except ValueError as e:
            raise ValueError(f"{file} -> {e}") from e
        ids.add(item["id"])
        names.add(item["name"].lower())
        results.append(item)
    require(master["default_game"] in ids, "missing default game")
    return sorted(results, key=lambda row: (row["id"] != master["default_game"], row["id"]))
