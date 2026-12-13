import glob, os, subprocess, sys
from PIL import Image
S=os.getcwd().replace('\\','/'); P='C:/Users/Droga/Documents/Unreal Projects/MCP_Test'; O=S+'/story'; os.makedirs(O,exist_ok=True)
def src(k):
    for pat in (f'{S}/hist/{k}.*',f'{P}/Saved/Shots/{k}.*',f'{S}/{k}'):
        g=glob.glob(pat)
        if g: return g[0]
    raise SystemExit('missing '+k)
n=0
def im(k,box=None,w=1400):
    """box: fractions of the picture."""
    global n; n+=1; i=Image.open(src(k)).convert('RGB')
    if box: i=i.crop(tuple(int(v*(i.width if j%2==0 else i.height)) for j,v in enumerate(box)))
    if i.width>w: i=i.resize((w,int(i.height*w/i.width)),Image.LANCZOS)
    f=f'{O}/i{n:02d}.jpg'; i.save(f,quality=88); return 'file:///'+f
def tile(k,c,r,cols,rows): return (c/cols,r/rows,(c+1)/cols,(r+1)/rows)
def pic(u,style='',cap='',fit='cover'):
    pos='0' if fit=='contain' else '18%'
    return f'<figure style="{style}" class="{fit}"><div class="ph"><img src="{u}" style="object-fit:{fit};object-position:50% {pos}"></div>'+(f'<figcaption>{cap}</figcaption>' if cap else '')+'</figure>'
pages=[]
def page(kicker,title,body,cls=''): pages.append(f'<section class="{cls}"><header><span class="k">{kicker}</span><h1>{title}</h1></header><main>{body}</main><footer><span>DROGUNZ</span><span>{len(pages)+1}</span></footer></section>')
EDIT=(0,.10,.795,.93)
# ---------------------------------------------------------------- 1 cover
cover=im('0308',w=1600)
pages.append(f'<section class="cover" style="background-image:url({cover})"><div class="ct"><div class="t1">From one question to a game</div><div class="t2">How the project, and the way we work, grew in eleven days</div><div class="t3">28 November to 8 December 2026</div></div></section>')
# ---------------------------------------------------------------- 2 summary
page('In short','The game changed every day. So did how we make it.',f'''
<div class="two" style="height:322px">{pic(im('0009'),'','<b>30 November.</b> One gun, red cylinders that chase you, white boxes.')}{pic(im('monsters',tile('',1,2,3,3)),'','<b>8 December.</b> Same camera, same chase, the Warden.')}</div>
<div class="stats"><div><b>1 to 15</b><span>guns</span></div><div><b>1 to 7</b><span>kinds of enemy, boss and tumor included</span></div><div><b>0 to 21,441</b><span>lines of C++</span></div><div><b>19</b><span>playable builds exported</span></div></div>
<p class="lead">One thing never changed: the AI. The same model did all of it. What grew was the method: what you asked for, what I could see and test, and what we wrote down.</p>''')
# ---------------------------------------------------------------- 3 timeline
T=[('28 Nov','First night','A man, a torch and rope tentacles',im('BlankGame_026')),('28-29 Nov','The city','A procedural city, as coloured blocks',im('NeonDistrict_021',(.12,.2,.88,.95))),('30 Nov','Drogunz starts','Grey box to boss fight in one evening',im('0006')),('1 Dec','Dark and gory','Light, blood, fog, monsters',im('0022',(.2,.1,.85,1))),('2 Dec','Endless','Random rooms and 15 weapons',im('0076',EDIT)),('3-5 Dec','Reasons to return','Saves, unlocks, the hub',im('0085',EDIT)),('6 Dec','Black and white','The look, the desert, the comic, sound',im('0138',(.1,.1,.9,.97))),('7 Dec','A real hero','Cards, Blender, 72 animations, a film',im('0227',(.08,.05,.92,.95))),('8 Dec','Monsters','Six sculpted bodies, 147 rewards',im('monsters',(0,0,.333,.333)))]
page('The whole story','Eleven days at a glance','<div class="tl">'+''.join(f'<div><div class="ph"><img src="{u}"></div><i>{d}</i><b>{t}</b><span>{x}</span></div>' for d,t,x,u in T)+'</div>')
# ---------------------------------------------------------------- 4 first night
page('28 November','Before Drogunz: the first night',f'''
<div class="cols" style="grid-template-columns:1fr 1fr 330px">{pic(im('BlankGame_009'),'','The first hour: a person in an empty world')}{pic(im('BlankGame_030'),'','An hour later: night, a torch, ropes down to the ground')}
<div class="txt"><blockquote>what do i have selected?</blockquote><p>That was the first thing you asked me in Unreal. An hour later it was night, the hero carried a torch, and you wanted more:</p><blockquote>give my character tenticles on head thath behave like rope</blockquote><p>Ten days later the Drogunz wardrobe got tentacles and snake hair with real physics. <b>The idea was there on the first night.</b> We just couldn't build it well yet.</p></div></div>''')
# ---------------------------------------------------------------- 5 city
page('28 to 29 November','The city that taught us how not to work',f'''
<div class="cols" style="grid-template-columns:1.25fr 1fr">{pic(im('NeonDistrict_026'),'','Where it stopped: the first real buildings among coloured blocks')}
<div class="txt"><div class="big">80 messages<small>in one day, most of them approvals</small></div><p>Every step was planned, approved, run exactly once and checked. Two power cuts hit us, and we recovered from both.</p><p>It was safe, and it was slow. After a full day there was a city plan, but nothing to play.</p><p class="turn"><b>What changed next:</b> Drogunz began with short goals and a playtest after each. You stopped approving steps and started judging results.</p></div></div>''')
# ---------------------------------------------------------------- 6 30 Nov
rows=[('21:08','First commit'),('21:33','Top-down camera'),('21:54','Gun, chasing enemies, health bar'),('22:05','Waves and dash'),('23:20','Upgrade cards'),('23:42','Three more enemies'),('23:58','Three rooms with doors'),('00:20','Boss, menus, end screens')]
page('30 November','A whole game loop in three hours',f'''
<div class="cols" style="grid-template-columns:340px 1.45fr 1fr"><div class="txt"><table class="log">{''.join(f'<tr><td>{a}</td><td>{b}</td></tr>' for a,b in rows)}</table><p>From the first saved version to a boss fight: <b>3 hours and 12 minutes</b>.</p><p>The requests were tiny: "Waves + dash". "Yes, hit feedback". "Build upgrade cards".</p></div>
{pic(im('0007',(.14,.27,.67,.80)),'','The first upgrade cards',fit='contain')}{pic(im('0011',(.3,0,.7,1)),'','The first three rooms, from above')}</div>''')
# ---------------------------------------------------------------- 7 1 Dec
page('1 December','Dark and gory',f'''
<div class="three" style="height:330px">{pic(im('0017',(.16,.2,.62,.9)),'','01:41. A spotlight on a mannequin')}{pic(im('0022',(.15,.1,.9,1)),'','15:17. Room 3 turns red')}{pic(im('0055',(0,.1,1,1)),'','20:18. The first real monsters')}</div>
<blockquote class="wide">i want it dark and gory</blockquote><p class="lead">You gave a mood, not a list. I turned it into a plan in the vault, and we worked through it: light, glow, surfaces, blood, fog, monsters, hero. It was the first time art direction led and the code followed.</p>''')
# ---------------------------------------------------------------- 8 2 Dec
page('2 December','The game becomes endless',f'''
<div class="cols" style="grid-template-columns:.75fr 1.75fr 300px">{pic(im('0076',EDIT),'','The laser rifle, one of 15 new weapons')}{pic(im('0075',(.06,.24,.74,.72)),'','The first boss armory',fit='contain')}
<div class="txt"><div class="big">4,182 lines<small>of C++ in the first code commit</small></div><p>Until now I built by operating the Unreal editor. The arsenal was too big for that, so I started writing real code.</p><p>That is the moment the project sped up: one file could hold 15 weapons.</p><p class="turn"><b>Lesson:</b> your friend's PC had crashed on an earlier build. After that, builds came with a safe mode and instructions.</p></div></div>''')
# ---------------------------------------------------------------- 9 3-5 Dec
page('3 to 5 December','Reasons to come back',f'''
<div class="cols" style="grid-template-columns:1.3fr 1fr">{pic(im('0085',EDIT),'','The first hub: weapons to unlock, history, loadout',fit='contain')}
<div class="txt"><p>You designed the progression: own many upgrades, equip three, and they grow during a run. We built it in stages, one commit each.</p><p>Then you caught this:</p><blockquote>things you said you implemented are not there</blockquote><p>You were right. The code was finished, but there were <b>no screens</b> for it. You could only reach it with console commands.</p><p class="turn"><b>Lesson:</b> done means you can see it and press it. The hub on the left was the answer.</p></div></div>''')
# ---------------------------------------------------------------- 10 6 Dec
page('6 December','The day it got a face',f'''
<div class="four">{pic(im('0095',(.12,.08,.88,.95)),'','Morning, 21:35 the night before: colour'.replace('Morning, 21:35 the night before: colour','<b>Before:</b> murky green'))}{pic(im('0138',(.08,.08,.95,.97)),'','<b>After:</b> black, white and blood')}{pic(im('0178',(.05,.06,.95,.97)),'','THE DUNES, a second level')}{pic(im('0195',(.1,.12,.9,.9)),'','Your comic as the story')}</div>
<p class="lead">"We go monochrome." That one decision did more for the game than any feature: it hid weak assets, made enemies and danger easy to read, and gave Drogunz its own face. The same day brought the desert, four comic chapters and all the sound.</p>''')
# ---------------------------------------------------------------- 11 7 Dec
page('7 December, night','From guessing to measuring',f'''
<div class="cols" style="grid-template-columns:1.15fr 1fr">{pic(im('0227'),'','The new menu, after a reference picture you sent')}
<div class="txt"><blockquote>balance it yourself like a king</blockquote><p>I couldn't feel the game, so I built a machine that could: a hidden test range that fired all 15 weapons with random cards and wrote down the damage.</p>
<table class="data"><tr><th>How much stronger, compared to the start</th><th>You, before</th><th>You, after</th><th>Enemies</th></tr><tr><td>Floor 2</td><td>5x</td><td>5x</td><td>3.5x</td></tr><tr><td>Floors 3-4</td><td>16x</td><td>13x</td><td>10x</td></tr><tr><td>Floor 5</td><td>30x</td><td>25x</td><td>30x</td></tr><tr><td>Floor 8</td><td>231x</td><td>120x</td><td>189x</td></tr></table>
<p>Late in a run the best gun had been <b>34 times</b> stronger than the worst. Afterwards it was about 3.</p></div></div>''')
# ---------------------------------------------------------------- 12 Blender
page('7 December, day','A hero of our own',f'''
<div class="three" style="height:372px">{pic(im('0273',(.25,0,.75,1)),'','Your model, cleaned and rigged in Blender')}{pic(im('0282',(0,0,1,.75)),'','Your guns, scaled and posed',)}{pic(im('0335',(.5,.333,1,.667)),'','A frame from the film, which is paused')}</div>
<p class="lead">Connecting Blender gave me new hands. Your hero was rigged, learned to hold 15 guns and got 72 animations, all made for him. That evening the first comic became a one-minute 3D film, made with free tools on your own PC, while I watched the graphics card's temperature.</p>''')
# ---------------------------------------------------------------- 13 monsters
page('8 December','Monsters with an identity',f'''
<div class="cols" style="grid-template-columns:250px 1.75fr 1.15fr">{pic(im('0109',(0,.06,1,1)),'','<b>Before:</b> free store monsters, red outline')}{pic(im('monsters',(.34,.40,.66,.56)),'','<b>After:</b> frozen, slowed, burning, marked',fit='contain')}{pic(im('monster_models'),'','Six bodies, sculpted with mathematics',fit='contain')}</div>
<p class="lead">It began with one complaint: the thing that spawns enemies "is jus a blob". I sculpted a tumor from code, you called it insane, and that same night every enemy got its own body, colour and warning before it attacks. Nothing was bought or downloaded.</p>''')
# ---------------------------------------------------------------- 14 cosmetics
g=[('0366',0,0,4),('0366',3,0,4),('0365',1,2,6),('0365',3,2,6),('0366',4,1,4),('0366',1,2,4),('0366',3,2,4),('0365',3,1,6)]
page('8 December','Wear what you slay',f'''
<div class="grid8">{''.join(pic(im(k,tile('',c,r,5,h))) for k,c,r,h in g)}</div>
<p class="lead"><b>147 rewards</b>, and each one fits the deed. Kill a hundred spiders and you get their legs. Die once and you carry your own coffin. Cloth, hair and tentacles move with the hero: the rope idea from the very first night, finally done right.</p>''')
# ---------------------------------------------------------------- 15 hero
H=[('30 Nov','A low-poly figure',im('0006',(.42,.38,.56,.62))),('1 Dec','The mannequin',im('0017',(.27,.45,.51,.72))),('2-6 Dec','The Revenant',im('0109',(.36,.28,.92,1))),('7 Dec, night','Your hero, first version',im('0220',tile('',0,0,7,4))),('7 Dec, evening','Your hero, in Blender',im('0308',(.05,.28,.38,.95))),('8 Dec','Dressed by milestones',im('0366',(.2,0,.4,.25)))]
page('One thing, six versions','The hero',f'<div class="six">'+''.join(f'<div><div class="ph"><img src="{u}"></div><i>{d}</i><b>{t}</b></div>' for d,t,u in H)+'</div><p class="lead">Every time you said it wasn\'t good enough, the next one was. The poses were rejected three times after they had already passed my own tests. <b>My tests can find bugs. Only your eye can tell whether it feels right.</b></p>')
# ---------------------------------------------------------------- 16 chart
D=[('30 Nov',711,219,0),('1 Dec',656,260,0),('2 Dec',367,222,0),('3 Dec',65,77,0),('5 Dec',137,188,0),('6 Dec',697,722,0),('7 Dec',23,590,80),('8 Dec',0,154,0)]
Cx=['#e0483e','#3987e5','#c98500']; W,Hh=760,400; mx=1500; bars=''
for i,(d,*v) in enumerate(D):
    x=60+i*86; y=Hh-40; tot=sum(v); top=[k for k in range(3) if v[k]][-1]
    for k in range(3):
        if not v[k]: continue
        h=v[k]/mx*(Hh-80); y-=h; r=4 if k==top else 0
        bars+=f'<path d="M{x},{y+h} v{-(h-r):.1f} q0,{-r} {r},{-r} h{46-2*r} q{r},0 {r},{r} v{h-r:.1f} z" fill="{Cx[k]}" stroke="#0c0c0e" stroke-width="2"/>'
    bars+=f'<text x="{x+23}" y="{y-8:.0f}" class="v">{tot:,}</text><text x="{x+23}" y="{Hh-18}" class="a">{d}</text>'
grid=''.join(f'<line x1="50" x2="750" y1="{Hh-40-t/mx*(Hh-80):.0f}" y2="{Hh-40-t/mx*(Hh-80):.0f}" stroke="#26262a"/><text x="44" y="{Hh-36-t/mx*(Hh-80):.0f}" class="a" text-anchor="end" style="text-anchor:end">{t:,}</text>' for t in (0,500,1000,1500))
page('How I evolved','Same brain, better hands',f'''
<div class="cols" style="grid-template-columns:770px 1fr"><div><div class="ct2">My actions per day, by tool</div><div class="leg"><span><i style="background:{Cx[0]}"></i>Unreal editor</span><span><i style="background:{Cx[1]}"></i>Code, scripts and files</span><span><i style="background:{Cx[2]}"></i>Blender</span></div><svg width="770" height="{Hh}" viewBox="0 0 770 {Hh}">{grid}{bars}</svg></div>
<div class="txt"><p>On the first day, <b>three out of four</b> actions were me operating the Unreal editor, one step at a time.</p><p>By 8 December there were <b>none</b>. I wrote the game, the tests and even the 3D models as code.</p><p>And the bars got shorter while the results got bigger: the whole monster set, the tumor and 147 rewards fit into one of the smallest bars, on the right.</p><p class="note">Counted from our session logs, Drogunz only. Days in UTC. Planning and messages are not counted.</p></div></div>''')
# ---------------------------------------------------------------- 17 ladder
L=[('30 Nov','Memory','You connected the Obsidian vault. I forget everything between sessions; the vault does not.'),('30 Nov','A safety net','Git. Every step could be undone, so we could be bold.'),('2 Dec','Code','C++ instead of clicking. One file, 15 weapons.'),('6 Dec','Eyes','Screenshots of my own work, dozens on one sheet. I saw the upside-down guns too late; then I started looking first.'),('7 Dec','Measuring','A second copy of the game that plays and tests itself while you keep yours open.'),('7 Dec','Blender','Rigging, posing, animating, filming.'),('8 Dec','Making art','Sculpting from mathematics: no store, no downloads, exactly our style.')]
page('How I evolved','Seven things I did not have at the start','<div class="ladder">'+''.join(f'<div><i>{a}</i><b>{b}</b><span>{c}</span></div>' for a,b,c in L)+'</div><p class="lead">To be honest about it: I did not learn the way a person does. Each time, we <b>wrote the lesson down</b> or built it into a tool, so the next session started ahead of the last one.</p>')
# ---------------------------------------------------------------- 18 you
Q=[('30 Nov','Add a sky light and save the level','You gave me steps.'),('30 Nov','Waves + dash','You gave me features.'),('1 Dec','i want it dark and gory','You gave me a mood.'),('6 Dec','for the menus go minimalistic we go monochrome color style','You made the decision that defined the game.'),('7 Dec','balance it yourself like a king','You gave me trust.'),('8 Dec','every mob to have identity [...] use all youre power','You gave me a standard, and left the rest to me.')]
page('How you evolved','From giving steps to directing','<table class="quotes">'+''.join(f'<tr><td>{a}</td><td><q>{b}</q></td><td>{c}</td></tr>' for a,b,c in Q)+'</table><p class="lead">In the city project you approved nearly every step. On the last day of Drogunz, one message became six monsters. You didn\'t lose control: you moved it from <b>how</b> to <b>what is good enough</b>.</p>')
# ---------------------------------------------------------------- 19 mistakes
M=[('Bullets destroyed the frame rate','I gave every bullet its own light.','No lights on anything that spawns in bulk'),('Features you could not find','I built the code and forgot the screens.','Done means visible'),('Guns upside down, effects stuck on screen','I shipped without looking.','Look at every picture before you do'),('Poses that looked wrong','They passed my tests, not your eye.','Your eye decides on feel'),('Enemies left the arena','A low wall I built for the camera. It could block a whole run.','Guard against what must never happen'),('"It is in the editor"','I said it was rebuilt before I checked. It had failed.','Check first, then report')]
page('What went wrong','My mistakes, and the rule each one left behind','<table class="mist"><tr><th>What happened</th><th>Why</th><th>The rule now</th></tr>'+''.join(f'<tr><td><b>{a}</b></td><td>{b}</td><td>{c}</td></tr>' for a,b,c in M)+'</table>')
# ---------------------------------------------------------------- 20 now
page('Where we stand','A real game, and three things to do next',f'''
<div class="cols" style="grid-template-columns:1fr 1fr"><div class="txt"><h2>What exists today</h2><ul><li>An endless run of random rooms, with bosses</li><li>15 weapons with mastery and Giga tiers</li><li>Over 80 cards, 254 milestones, 10 ranks</li><li>Our own hero, monsters, menus, story and sound</li><li>BW14, ready to play</li></ul><h2>What is unfinished</h2><ul><li>The desert level, locked for now</li><li>The film of the first comic</li><li>A full test run of BW14</li></ul></div>
<div class="txt"><h2>What I would do next</h2><ol><li><b>Save the work in Git.</b> Nothing has been committed since 6 December. The hero, the monsters and the wardrobe exist only on this PC, and the online copy on GitHub stops at 2 December. This is the biggest risk we have.</li><li><b>Play BW14 to the end.</b> Late waves and the new boss need your eye.</li><li><b>Give it to friends again.</b> Their first ten minutes will tell us what to build.</li></ol><blockquote>things like this will make us a powerhouse</blockquote><p class="note">Your message, 7 December.</p></div></div>''')

css='''
@font-face{font-family:Lib;src:url(file:///%P%/Content/Arena/UI/Fonts/LinLibertine_R_G.ttf)}@font-face{font-family:Lib;font-style:italic;src:url(file:///%P%/Content/Arena/UI/Fonts/LinLibertine_RI_G.ttf)}@font-face{font-family:LibD;src:url(file:///%P%/Content/Arena/UI/Fonts/LinLibertine_DR_G.ttf)}
@page{size:1280px 720px;margin:0}*{box-sizing:border-box}html,body{margin:0;background:#0c0c0e;-webkit-print-color-adjust:exact;print-color-adjust:exact}
section{width:1280px;height:720px;position:relative;overflow:hidden;page-break-after:always;background:#0c0c0e;color:#d8d6d0;font:17px/1.5 "Segoe UI",sans-serif;padding:46px 64px 40px;display:flex;flex-direction:column}
header{margin-bottom:22px}.k{color:#e0483e;font:italic 18px Lib;letter-spacing:.3px}h1{font:400 40px/1.15 LibD;color:#f4f2ec;margin:2px 0 0}h2{font:400 23px LibD;color:#f4f2ec;margin:0 0 6px}
main{flex:1;min-height:0;display:flex;flex-direction:column}footer{display:flex;justify-content:space-between;font:13px Lib;color:#77757a;letter-spacing:1px;margin-top:14px}
figure{margin:0;display:flex;flex-direction:column;min-height:0;min-width:0}.ph{flex:1;min-height:0;background:#000;overflow:hidden}.ph img{width:100%;height:100%;object-fit:cover;display:block}figcaption{font-size:14px;color:#a3a19c;padding-top:7px;min-height:30px}figcaption b{color:#f4f2ec}figure.contain .ph{background:none;flex:0 1 auto}figure.contain .ph img{height:auto}figure.contain{justify-content:flex-start}
.two,.three,.four,.cols{display:grid;gap:22px}.two{grid-template-columns:1fr 1fr}.three{grid-template-columns:repeat(3,1fr)}.four{grid-template-columns:1fr 1fr 1fr 1.75fr;height:372px}.cols{flex:1;min-height:0}.cols>figure,.cols>div{min-height:0}
.lead{font:22px/1.45 Lib;color:#e9e6df;margin:20px 0 0;max-width:1120px}.lead b{font-weight:400;color:#ff8a80}
.stats{display:grid;grid-template-columns:repeat(4,1fr);gap:22px;margin-top:14px}.stats div{border-top:1px solid #3a3a3e;padding-top:8px}.stats b{display:block;font:400 32px/1.1 LibD;color:#f4f2ec}.stats span{font-size:14px;color:#a3a19c}
.tl{display:grid;grid-template-columns:repeat(5,1fr);grid-template-rows:1fr 1fr;gap:22px 20px;flex:1;min-height:0}.tl>div,.six>div{display:flex;flex-direction:column;min-height:0}.tl i,.six i,.ladder i{font:italic 16px Lib;color:#e0483e;margin-top:8px}.tl b,.six b{font:400 20px/1.2 LibD;color:#f4f2ec}.tl span{font-size:13.5px;line-height:1.35;color:#a3a19c}
.txt p{margin:0 0 13px}.txt b,.lead b{color:#fff}blockquote{margin:4px 0 14px;padding:0;font:italic 25px/1.3 Lib;color:#ff8a80}blockquote:before{content:"\\201C"}blockquote:after{content:"\\201D"}blockquote.wide{margin:22px 0 0;font-size:30px}
.big{font:400 46px/1 LibD;color:#f4f2ec;margin-bottom:18px}.big small{display:block;font:15px/1.4 "Segoe UI";color:#a3a19c;margin-top:6px}.turn{color:#e9e6df;border-top:1px solid #3a3a3e;padding-top:12px}
table{border-collapse:collapse;width:100%}.log td{padding:5px 0;font-size:17px;border-bottom:1px solid #222226}.log td:first-child{width:70px;color:#e0483e;font:italic 18px Lib}.log{margin-bottom:16px}
.data{font-size:15px;margin:4px 0 14px}.data th{font-weight:400;color:#a3a19c;text-align:right;padding:4px 0 4px 10px;font-size:13px;vertical-align:bottom}.data th:first-child{text-align:left}.data td{text-align:right;padding:5px 0;border-top:1px solid #2a2a2e}.data td:first-child{text-align:left}
.grid8{display:grid;grid-template-columns:repeat(8,1fr);grid-template-columns:repeat(4,1fr);grid-template-rows:1fr 1fr;gap:10px;flex:1;min-height:0}.six{display:grid;grid-template-columns:repeat(6,1fr);gap:18px;height:372px}
.ct2{font-size:16px;color:#f4f2ec}.leg{display:flex;gap:22px;font-size:14px;color:#c9c7c1;margin:4px 0 6px}.leg i{display:inline-block;width:12px;height:12px;border-radius:2px;margin-right:7px;vertical-align:-1px}svg text{font-family:"Segoe UI"}.v{fill:#e9e6df;font-size:14px;text-anchor:middle}.a{fill:#8f8d88;font-size:13px;text-anchor:middle}.note{font-size:13px;color:#8f8d88}
.ladder{flex:1;margin-bottom:4px;display:flex;flex-direction:column;justify-content:space-between;min-height:0}.ladder>div{display:grid;grid-template-columns:90px 190px 1fr;align-items:baseline;border-top:1px solid #2a2a2e;padding-top:5px}.ladder i{margin:0}.ladder b{font:400 24px LibD;color:#f4f2ec}
.quotes td{padding:13px 0;border-top:1px solid #2a2a2e;vertical-align:baseline}.quotes td:first-child{width:90px;color:#e0483e;font:italic 17px Lib}.quotes q{font:italic 23px/1.3 Lib;color:#f4f2ec}.quotes td:last-child{width:400px;padding-left:30px;color:#c9c7c1}
.mist th{font-weight:400;color:#8f8d88;text-align:left;font-size:14px;padding-bottom:6px}.mist td{border-top:1px solid #2a2a2e;padding:14px 26px 14px 0;vertical-align:top}.mist td:nth-child(1){width:330px}.mist b{color:#f4f2ec;font:400 21px/1.25 LibD}.mist td:last-child{width:340px;color:#ff8a80;padding-right:0}
ul,ol{margin:0 0 18px;padding-left:22px}li{margin-bottom:7px}ol li{margin-bottom:12px}
.cover{padding:0;background-size:cover;background-position:center 20%}.ct{position:absolute;left:0;right:0;bottom:0;padding:150px 64px 50px;background:linear-gradient(transparent,rgba(0,0,0,.94) 60%)}.t1{font:400 54px/1.1 LibD;color:#fff}.t2{font:24px Lib;color:#d8d6d0;margin-top:8px}.t3{font:italic 18px Lib;color:#ff8a80;margin-top:12px}
'''.replace('%P%',P.replace(' ','%20'))
open(O+'/story.html','w',encoding='utf-8').write(f'<!doctype html><html lang="en"><head><meta charset="utf-8"><title>Drogunz: from one question to a game</title><style>{css}</style></head><body>{"".join(pages)}</body></html>')
out=P+'/Portfolio/DROGUNZ_Our_Story.pdf'
subprocess.run([r'C:\Program Files\Google\Chrome\Application\chrome.exe','--headless=new','--disable-gpu','--no-first-run',f'--user-data-dir={O}/prof','--allow-file-access-from-files','--no-pdf-header-footer','--virtual-time-budget=8000',f'--print-to-pdf={out}','file:///'+O+'/story.html'],capture_output=True,timeout=120)
print(len(pages),os.path.getsize(out)//1000,'KB')
