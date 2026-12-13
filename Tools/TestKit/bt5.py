import sys
RX,RY,OUTN=sys.argv[1:4]
import subprocess,glob,os,re
from PIL import Image
s=r'C:\Users\Droga\AppData\Local\Temp\claude\ffd05a74ef3b2bd0\b6d5e220-9a79-46fb-aeee-fecc40ad74be\scratchpad'; q=s+r'\tp'
U=r'C:\Users\Droga\Epic Games\UE_5.8\Engine'
b=subprocess.run([U+r'\Build\BatchFiles\Build.bat','MCP_TestEditor','Win64','Development','-Project='+q+r'\MCP_Test.uproject','-WaitMutex','-NoHotReloadFromIDE'],capture_output=True,text=True,errors='replace')
if b.returncode: print('\n'.join([l for l in b.stdout.splitlines() if 'error' in l.lower()][:12])); raise SystemExit
for f in glob.glob(q+r'\Saved\hero_*.png'): os.remove(f)
p=subprocess.Popen([U+r'\Binaries\Win64\UnrealEditor.exe',q+r'\MCP_Test.uproject','/Game/Maps/MainMenu','-game','-windowed','-ForceRes','-ResX='+RX,'-ResY='+RY,'-herotest','-nosound','-nosplash','-unattended'])
try: p.wait(420)
except Exception: p.kill(); print('killed')
f=sorted(glob.glob(q+r'\Saved\hero_*.png')); print(len(f))
for l in open(q+r'\Saved\Logs\MCP_Test.log',errors='replace'):
    if re.search('Fatal|Assertion|SK_Hero|HeroHair|Weapon model',l): print(l.strip()[:200])
if f:
    n=4;w=640;hh=int(640*int(RY)/int(RX));o=Image.new('RGB',(n*w,((len(f)+n-1)//n)*hh))
    for i,k in enumerate(f): o.paste(Image.open(k).convert('RGB').resize((w,int(w*int(RY)/int(RX)))),((i%n)*w,(i//n)*hh))
    o.save(s+'/'+OUTN+'.png')




