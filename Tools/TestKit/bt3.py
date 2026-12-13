import subprocess,glob,os,re
from PIL import Image
s=r'C:\Users\Droga\AppData\Local\Temp\claude\ffd05a74ef3b2bd0\b6d5e220-9a79-46fb-aeee-fecc40ad74be\scratchpad'; q=s+r'\tp'
U=r'C:\Users\Droga\Epic Games\UE_5.8\Engine'
b=subprocess.run([U+r'\Build\BatchFiles\Build.bat','MCP_TestEditor','Win64','Development','-Project='+q+r'\MCP_Test.uproject','-WaitMutex','-NoHotReloadFromIDE'],capture_output=True,text=True,errors='replace')
if b.returncode: print('\n'.join([l for l in b.stdout.splitlines() if 'error' in l.lower()][:12])); raise SystemExit
for f in glob.glob(q+r'\Saved\hero_*.png'): os.remove(f)
p=subprocess.Popen([U+r'\Binaries\Win64\UnrealEditor.exe',q+r'\MCP_Test.uproject','/Game/Maps/Endless_Main','-game','-windowed','-ForceRes','-ResX=640','-ResY=360','-herotest','-nosound','-nosplash','-unattended','-ExecCmds=sg.ShadowQuality 0,sg.GlobalIlluminationQuality 0,sg.ReflectionQuality 0,sg.EffectsQuality 0,sg.PostProcessQuality 0,t.MaxFPS 0,r.VSync 0'])
try: p.wait(1500)
except Exception: p.kill(); print('killed')
f=sorted(glob.glob(q+r'\Saved\hero_*.png')); print(len(f))
for l in open(q+r'\Saved\Logs\MCP_Test.log',errors='replace'):
    if re.search('Fatal|Assertion|SK_Hero|HeroHair|Weapon model',l): print(l.strip()[:200])
if f:
    n=3;w=960;hh=540;o=Image.new('RGB',(n*w,((len(f)+n-1)//n)*hh))
    for i,k in enumerate(f): o.paste(Image.open(k).convert('RGB').resize((w,hh)),((i%n)*w,(i//n)*hh))
    o.save(s+r'\hs.png')



