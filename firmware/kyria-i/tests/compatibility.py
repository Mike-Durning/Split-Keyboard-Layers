"""Final image checks with physical devices disconnected from the emulator."""
from pathlib import Path
import hashlib,sys,json,struct
from pad_fixture import Fixture,LEFT,RIGHT,ATTACK,pad
from arm_harness import Machine

def extract(folder):
    raw=(folder/'candidate.uf2').read_bytes()
    rom=b''.join(raw[i+32:i+288] for i in range(0,len(raw),512))
    sym={r[3]:(int(r[0],16)-0x10000000,int(r[1],16))
         for r in map(str.split,(folder/'candidate.sym').read_text().splitlines()) if len(r)==4}
    def get(name):
        i,n=sym[name]
        assert 0<=i and i+n<=len(rom) and n
        return rom[i:i+n]
    return get

def compare(old,new,baseline="D Melee"):
    expected={'H':'b38eedea06521d763ff9a742fbf77b89d1aa7fed9bcfd23e34fe15d01dcf511c',
              'G':'1df72a7626e5f40b1fdbfdd08d243d4f8135e2895ee58a294a4c16d0425bf9ae',
              'D Melee':'8f6e9c5fcadc8e4503541200a8a5a6a009ab06cd3067c0c401e22601aa090b8b'}
    assert hashlib.sha256((old/'candidate.uf2').read_bytes()).hexdigest()==expected[baseline]
    a,b=extract(old),extract(new)
    for name in 'DeviceDescriptor ConfigurationDescriptor KeyboardReport SharedReport RawReport encoder_map keymaps'.split():
        assert a(name)==b(name),name
    for name in ['vial.json','keymap.json','candidate-schema.json']:
        assert json.loads((old/name).read_text())==json.loads((new/name).read_text())
    for left in [True,False]:
        d,g=Machine(old,left),Machine(new,left)
        for m in [d,g]:
            for i,k in enumerate([4,5,6,0xe0,0xe1]):
                m.set_key(1 if left else 5,1+i,k)
        for bits in [2,6,14,12,8,0,16,18,16,0,32,34,32,0]:
            before=d.change(bits<<8)
            after=g.change(bits<<8)
            assert before==after and after and all(len(r)==8 for r in after)
            assert not g.calls['game_pass'] and not g.calls['controller_batch']
    print('All',baseline,'USB descriptors, Vial layout, EEPROM schema, switches, encoders and 28 ordinary typing/modifier batches match')

def pressure(folder):
    for left in (True,False):
        for flags in (20,21):
            m=Fixture(folder,left)
            m.mode(flags)
            key=LEFT if left else ATTACK
            first=pad(-127) if left else pad(b=1)
            m.block_posts=True
            assert m.update([key])==[]
            assert m.update([])==[]
            assert m.update([key])==[]
            m.mode(0,False)
            m.block_posts=False
            assert m.update([key])==[first,pad(),first]
            assert m.update([])==[pad()]
            m.mode(0)
            assert not m.update([])
    print('Queue pressure held a pending report, preserved the release and repress, blocked premature exit and drained in order on both hands')

folder=Path(sys.argv[1])
pressure(folder)
if len(sys.argv)>2: compare(Path(sys.argv[2]),folder)
if len(sys.argv)>3: compare(Path(sys.argv[3]),folder,"G")

if len(sys.argv)>4: compare(Path(sys.argv[4]),folder,"H")
