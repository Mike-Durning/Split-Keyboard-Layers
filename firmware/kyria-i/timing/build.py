"""Build and test the foreground timing tool without opening HID or ETW."""
from pathlib import Path
import os,sys,subprocess
out=Path(sys.argv[1]).resolve()
src=Path(__file__).resolve().parent
r=src.parent/'recorder'
assert (out/'Fields.cs').is_file(),'Run recorder/build.py first'
csc=Path(os.environ['WINDIR'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
common=[csc,'/codepage:65001','/nologo','/platform:x64','/optimize+','/warnaserror+',
        '/r:System.Drawing.dll','/r:System.Windows.Forms.dll']
sources=[r/'Installed.cs',out/'Fields.cs']+[r/(n+'.cs') for n in ['Protocol','Profile','Device','Capture']]
sources+=[src/(n+'.cs') for n in ['HostEvents','PadEdges','UsbClock','Timeline']]
def run(args):
    subprocess.run(args,cwd=out,check=True)
run(common+['/target:winexe','/out:Kyria-I-Timing.exe']+sources+[src/'Session.cs',src/'Form.cs'])
run(common+['/out:TimingCheck.exe','/main:Check']+sources+[src/'Check.cs',src/'Fixture.cs',src/'Session.cs',src/'Form.cs'])
run([out/'TimingCheck.exe'])
vswhere=Path(os.environ['ProgramFiles(x86)'])/'Microsoft Visual Studio/Installer/vswhere.exe'
install=subprocess.check_output([vswhere,'-latest','-products','*','-requires',
    'Microsoft.VisualStudio.Component.VC.Tools.x86.x64','-property','installationPath'],text=True).strip()
assert install
vsdev=Path(install)/'VC/Auxiliary/Build/vcvars64.bat'
assert vsdev.is_file()
lines=['@echo off','call "'+str(vsdev)+'" >nul || exit /b 1']
for name,unit,opts in [('KyriaGamingUSB','usb_trace','advapi32.lib /link /SUBSYSTEM:WINDOWS'),
                       ('MarkerCheck','usb_test','')]:
    lines.append(f'cl /nologo /O2 /EHsc /std:c++17 /MT /W4 /WX /Fe:{name}.exe "{src/(unit+".cpp")}" {opts} || exit /b 1')
(out/'compile-timing.cmd').write_text('\n'.join(lines)+'\n')
run(['cmd.exe','/d','/c','compile-timing.cmd'])
run([out/'MarkerCheck.exe'])
print('Offline timing build complete. No device or trace session was opened.')
