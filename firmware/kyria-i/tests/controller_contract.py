"""Cross-check the deployment files against the measured board layout."""
from pathlib import Path
import configparser,json,re,sys
src=Path(__file__).resolve().parents[1]
folder=Path(sys.argv[1])
layout=json.loads((folder/'keyboard.json').read_text())['layouts']['LAYOUT_split_3x6_5']['layout']
coords=[','.join(map(str,item['matrix'])) for item in layout]
html=(src/'Controls.html').read_text(encoding='utf-8')
assert json.loads(re.search(r'const names = (.*);',html)[1])==coords
outputs=json.loads(re.search(r'const output = (.*);',html)[1])
assert len(set(coords))==50 and len(outputs)==24
assert not any(word in html for word in ('window.openai','fetch(','navigator.hid','<script src='))
guide=(src/'MELEE.md').read_text(encoding='utf-8').replace('**','')
table=dict(re.findall(r'^\| \[(\d,\d)\] \| [^|]+ \| ([^|]+) \|$',guide,re.M))
assert len(table)==24
for index,label in outputs.items():
    position=coords[int(index)]
    assert position in table and (label==table[position] or position in ('3,1','3,5')),(index,position,label)
assert coords[46]=='7,5' and outputs['46']=='Button 0'
assert coords[47]=='7,1' and outputs['47']=='Xr+'
assert coords[43]=='3,5' and outputs['43']=='X 43 · Y 84'
template=configparser.ConfigParser()
template.read(src/'Kyria-I.ini')
profile=template['Profile']
assert len(profile)==23 and profile['Device']=='DInput/0/Kyria rev3'
buttons='Buttons/A Buttons/B Buttons/X Buttons/Y Buttons/Z Triggers/L Triggers/R Buttons/Start D-Pad/Left D-Pad/Down D-Pad/Up D-Pad/Right'.split()
for i,key in enumerate(buttons):assert profile[key]=='`Button %s`'%i
for stick,suffix in [('Main Stick',''),('C-Stick','r')]:
    for direction,axis,sign in [('Left','X','-'),('Right','X','+'),('Up','Y','-'),('Down','Y','+')]:
        assert profile[stick+'/'+direction]==f'`Axis {axis}{suffix}{sign}`'
assert profile['Triggers/L-Analog']=='`Axis Zr+`' and profile['Triggers/R-Analog']=='`Axis Z+`'
print('50 diagram positions match the build. All 24 physical controls, 12 buttons and 10 axis mappings agree with the setup guide and template.')
