from pathlib import Path
import os, re, subprocess, sys

folder=Path(__file__).resolve().parent
out=Path(sys.argv[1]).resolve()
out.mkdir(exist_ok=True)
source=(folder.parent/'metrics/metrics.h').read_text()
names=re.search(r'enum field \{(.*?)FIELDS\s*\}',source,re.S).group(1)
fields=re.findall(r'\w+',names)
assert len(fields)==84 and fields[54]=='Mode' and fields[62]=='Linked'
spec=(folder.parent/'metrics/latency.h').read_text()
traces=re.findall(r'\w+',spec.split('enum trace_id {')[1].split('TRACE_COUNT')[0])
limits=spec.split('#define LIMITS ')[1].splitlines()[0]
assert len(traces)==30 and len(limits.split(','))==29
(out/'Fields.cs').write_text('static class Fields { public static readonly string[] Names={"'+
    '","'.join(fields)+'"}; public static readonly string[] Traces={"'+'","'.join(traces)+
    '"}; public static readonly int[] Limits={'+limits+'}; }\n')
csc=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
common=[csc,'/codepage:65001','/nologo','/optimize+','/warnaserror+']
sources=['Fields.cs',folder/'Installed.cs',folder/'Protocol.cs',folder/'Capture.cs',folder/'Profile.cs',folder/'TrialChecks.cs']
subprocess.run(common+['/out:Kyria-I-Recorder.exe']+sources+[folder/'Device.cs',folder/'Main.cs'],cwd=out,check=True)
subprocess.run(common+['/target:winexe','/r:System.Drawing.dll','/r:System.Windows.Forms.dll',
    '/out:Kyria-I-Split.exe']+sources+[folder/'Device.cs',folder/'SplitForm.cs'],cwd=out,check=True)
subprocess.run(common+['/target:winexe','/r:System.Drawing.dll','/r:System.Windows.Forms.dll',
    '/out:Kyria-I-Mode.exe']+sources+[folder/'Device.cs',folder/'ModeForm.cs'],cwd=out,check=True)
if '--simulate' in sys.argv:
    subprocess.run(common+['/out:Simulate.exe']+sources+[folder.parent/'tests/Simulate.cs'],cwd=out,check=True)
    subprocess.run([out/'Simulate.exe'],cwd=out,check=True)
