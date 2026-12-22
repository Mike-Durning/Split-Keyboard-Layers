"""Reference inheritance tests. The example is emitted only for native simulations."""
from copy import deepcopy
import json
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(root/"profiles"))
from generate import definitions, read, render
from resolve import catalog, unique

master, shipping = definitions(root/"profiles")
games = {**shipping, "example.json": read(root/"tests/example.json")}
base, custom = catalog(master,games)
assert len(shipping)==1 and base["id"]==1 and custom["id"]==42
assert len(base["roles"])==24 and base["behavior"]["reactivate"]
assert not custom["behavior"]["reactivate"] and custom["behavior"]["mod_x_y"]==0
assert custom["roles"]["jump_alt"]["output"]==0 and custom["roles"]["grab"]["output"] is None
assert custom["roles"]["primary"] == dict(position=[7,5],output=3)
new = deepcopy(master)
new["roles"]["primary"]["position"]=[2,4]
new["roles"]["special"]["position"]=[2,3]
new["roles"]["primary"]["output"]=None
new["behavior"].update(press_ms=4,release_ms=2,reactivate=True)
new["exceptions"]={"1,4":6,"1,2":5}
a,b=catalog(new,games)
assert a["roles"]["primary"]==dict(position=[2,4],output=None)
assert b["roles"]["primary"]==dict(position=[2,4],output=3)
assert a["roles"]["special"]["position"]==[2,3] and b["roles"]["special"]["position"]==[2,6]
assert a["behavior"]["press_ms"]==4 and b["behavior"]["press_ms"]==3
assert a["behavior"]["release_ms"]==b["behavior"]["release_ms"]==2
assert b["behavior"]["reactivate"] is False and b["exceptions"]=={"1,4":7,"1,2":5}
reset=deepcopy(games)
del reset["example.json"]["positions"]["special"]
del reset["example.json"]["behavior"]["reactivate"]
reset["example.json"]["exceptions"]["1,4"]=None
_,restored=catalog(new,reset)
assert restored["roles"]["special"]["position"]==[2,3] and restored["behavior"]["reactivate"]
assert restored["exceptions"]=={"1,2":5}

def bad(fn):
    try: fn()
    except ValueError: return
    raise AssertionError("accepted invalid input")

bad(lambda:json.loads('{"id":1,"id":2}',object_pairs_hook=unique))
for invalid in [
    {"id":1}, {"id":True}, {"id":0}, {"name":"Melee"}, {"name":"x"*20},
    {"positions":{"ghost":[0,6]}}, {"positions":{"primary":[0,0]}},
    {"positions":{"primary":[1,4]}}, {"positions":{"primary":[8,0]}},
    {"outputs":{"primary":5}}, {"outputs":{"primary":False}}, {"outputs":{"primary":"x-"}},
    {"outputs":{"primary":12}}, {"behavior":{"light":47}}, {"behavior":{"mid":128}},
    {"behavior":{"typo":0}}, {"behavior":{"reactivate":0}}, {"behavior":{"press_ms":0}},
    {"behavior":{"release_ms":21}}, {"behavior":{"mod_y_y":-1}}, {"behavior":{"x":128}},
    {"exceptions":{"7,6":3}}, {"exceptions":{"1,4":False}},
    {"exceptions":{f"{r},{c}":5 for r in (0,1) for c in range(1,6)}},
]:
    bad(lambda: catalog(master,{**shipping,"bad.json":{"id":12,"schema":1,"name":"Invalid",**invalid}}))

files=render(catalog(master,games),games)
assert files==render(catalog(master,dict(reversed(list(games.items())))),games)
assert "Example" not in (root/"gaming/catalog.c").read_text()
assert "Example" not in (root/"recorder/Installed.cs").read_text()
with tempfile.TemporaryDirectory() as d:
    import shutil
    p=Path(d)
    shutil.copytree(root/"profiles",p/"profiles")
    (p/"recorder").mkdir()
    (p/"gaming").mkdir()
    cmd=[sys.executable,"-B",str(p/"profiles/generate.py"),"--reset","melee.json","behavior","reactivate"]
    game=p/"profiles/games/melee.json"
    old=game.read_bytes()
    assert b'reactivate = False' in subprocess.check_output(cmd) and old==game.read_bytes()
    subprocess.check_output(cmd+["--write"])
    assert "reactivate" not in read(game)["behavior"]
    assert b'affected' in subprocess.check_output(cmd[:3]+["--compare",str(root/"profiles")])
if len(sys.argv)>1:
    target=Path(sys.argv[1])/"gaming"
    target.mkdir(parents=True)
    for name in ["catalog.c","catalog.h"]:
        (target/name).write_bytes(files["gaming/"+name].encode())
print("Master inheritance, independent fields, reset, preview, invalid catalogs and reproducibility passed")
