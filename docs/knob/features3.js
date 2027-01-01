// Third round: the sky, a desk pet, a sketchpad and music.
const HOUR=36e5,NOWMS=()=>Date.now(),clockAt=ms=>{const d=new Date(ms);return clock12(d.getHours()*60+d.getMinutes())};
const DEG='\u00b0',highText=a=>a>60?'OVERHEAD':a>35?'HALFWAY UP':a>15?'LOW':'VERY LOW';
const line=(x0,y0,x1,y1,c)=>{const n=Math.max(1,Math.ceil(Math.max(Math.abs(x1-x0),Math.abs(y1-y0))));for(let i=0;i<=n;i++)px(x0+(x1-x0)*i/n,y0+(y1-y0)*i/n,c)};
// The next time something is up in a dark sky, from now to a day ahead, and when it is highest during that spell
function bestView(at,from=NOWMS(),low=10){let first=null,top=null;for(let k=0;k<=96;k++){const ms=from+k*HOUR/4,ok=seen(sunAt(ms),ms).alt<-6&&seen(at(ms),ms).alt>low;if(ok){const s=seen(at(ms),ms);first??={ms,...s};if(!top||s.alt>top.alt)top={ms,...s}}else if(first)break}return first&&{first,top,now:first.ms===from}}
const risesAt=(at,from)=>{let p=seen(at(from),from).alt;if(p>0)return null;for(let k=1;k<=100;k++){const ms=from+k*HOUR/4,a=seen(at(ms),ms).alt;if(a>-.5)return ms}return null};

/* ---- the moon ---- */
const MARIA=[[-4,-5,3.4],[2,-6,2.6],[5,-3,2.4],[-7,0,3],[-3,2,2.2],[6,2,2],[1,0,1.6]],PITS=[[2,9],[-5,7],[8,-8],[-9,-6],[4,6]];
const moonName=p=>p<7||p>353?'NEW MOON':p<83?'WAXING CRESCENT':p<97?'FIRST QUARTER':p<173?'WAXING GIBBOUS':p<187?'FULL MOON':p<263?'WANING GIBBOUS':p<277?'LAST QUARTER':'WANING CRESCENT';
function bigMoon(X,Y,r,p){const k=Math.cos(p*D2R);for(let y=-r;y<=r;y++){const w=Math.sqrt(r*r+r*.6-y*y);for(let x=-Math.floor(w);x<=w;x++){const e=w*k,lit=p<180?x-e:-e-x,a=clamp(lit/2.2+.5,0,1);let b=1;for(const[u,v,q]of MARIA)if((x-u*r/13)**2+(y-v*r/13)**2<(q*r/13)**2)b=.68;for(const[u,v]of PITS)if(R(u*r/13)===x&&R(v*r/13)===y)b=.8;const s=(.13+.87*a)*b*(1-.18*(x*x+y*y)/(r*r));px(X+x,Y+y,rgb([250*s,240*s,(214+20*(1-a))*s]))}}}

/* ---- planets ---- */
const GLOBE={MERCURY:[9,(u,v)=>mix([176,160,146],[120,108,100],rnd(R(u*9)+R(v*9)*31)>.7?1:0)],VENUS:[11,(u,v)=>mix([255,226,160],[224,172,92],.5+.5*Math.sin(v*7+u*2))],MARS:[10,(u,v)=>v<-.82?[240,240,250]:mix([226,104,58],[150,58,40],Math.sin(u*3+v*5)>.45?.8:0)],JUPITER:[14,(u,v)=>(u-.4)**2*1.6+(v-.35)**2*5<.07?[206,86,54]:mix([236,212,178],[172,116,78],Math.sin(v*11)>.15?.75:0)],SATURN:[9,(u,v)=>mix([240,214,150],[196,160,100],Math.sin(v*9)>.3?.6:0)]};
function globe(n,X,Y,t){const[r,f]=GLOBE[n],ring=(front)=>{for(let a=0;a<240;a++){const q=a/240*6.283,s=Math.sin(q);if((s>0)!==front)continue;for(const k of[13,14,15.5])px(X+Math.cos(q)*k,Y+s*k*.26+Math.cos(q)*k*.16,k>15?'#8f7c58':'#d9c08a')}};if(n==='SATURN')ring(false);for(let y=-r;y<=r;y++)for(let x=-r;x<=r;x++)if(x*x+y*y<=r*r+r*.6){const l=clamp(1.08+(-x-y)*.5/r-.25,.22,1);px(X+x,Y+y,rgb(f((x/r+(n==='JUPITER'?0:0)),y/r).map(v=>v*l)))}if(n==='SATURN')ring(true)}
const PLANETS=Object.keys(GLOBE);

/* ---- desk pet ---- */
const PETS=[['PAPER PLANE',0],['LITTLE PROP',5],['BABY JET',12],['JUMBO',22]],CARE=['FUEL','WASH','FLY','NAP'],PETBODY=['#f2f4ff','#ffb020','#6db7ff','#ff7aa8'];
function pet(x,y,stage,o={}){const b=PETBODY[stage],dk=rgb(mix([1,3,5].map(i=>parseInt(b.slice(i,i+2),16)),[20,24,44],.42));x=R(x);y=R(y);
 if(stage===0){poly([[-10,-1],[10,-4],[-3,5]],x,y,b);poly([[-10,-1],[3,0],[-3,6]],x,y,dk);px(x+9,y-3,b)}
 else{const L=[0,7,9,12][stage],H=[0,4,4,5][stage];for(let j=-H;j<=H;j++){const w=L*Math.sqrt(1-(j/(H+.6))**2);box(x-w,y+j,w*2+1,1,b)}poly([[-L-2,-H-4],[-L+2,-H-4],[-L+6,0],[-L,0]],x,y,stage===3?'#ffd479':dk);
  box(x-3,y+2,[0,5,6,8][stage],2,dk);if(stage===1){const q=Math.floor((o.t||0)*14)%2;box(x+L+1,y-(q?4:1),1,q?9:3,o.still?'#6b7690':'#dfe6ff')}if(stage>1){box(x-2,y+4,5,2,'#5b657b');px(x+3,y+4,'#aeb6c8')}if(stage===3){for(let i=-6;i<3;i+=2)px(x+i,y-1,'#8a3a5c');box(x+3,y-H-1,6,1,b)}
  px(x-3,y+H+1,'#5b657b');px(x+4,y+H+1,'#5b657b')}
 const ex=x+[3,3,5,7][stage],ey=y+[-2,-1,-1,-1][stage],ink='#10131f';if(o.sleep){px(ex-1,ey,ink);px(ex,ey,ink);px(ex+2,ey,ink);px(ex+3,ey,ink)}else if((o.t||0)%3.1>.14){px(ex,ey,ink);px(ex,ey-1,ink);px(ex+3,ey,ink);px(ex+3,ey-1,ink)}
 if(stage){if(o.sad)for(const[q,w]of[[0,3],[1,2],[2,2],[3,3]])px(ex+q,ey+w-(w===2?0:0),ink);else for(const[q,w]of[[0,2],[1,3],[2,3],[3,2]])px(ex+q,ey+w,ink);if(!o.sad){px(ex-1,ey+1,'#ff6a7a')}}
 if(o.dirty)for(const[q,w]of[[-5,0],[-2,-2],[1,1],[-7,2],[-1,2]])px(x+q,y+w,'#7a5a34')}

/* ---- sketchpad ---- */
const INK=[['WHITE','#ffffff'],['AMBER','#ffb020'],['RED','#ff5a4d'],['GREEN','#3ee07f'],['BLUE','#5aa9ff'],['PINK','#ff7ac0']],TOOLS=[...INK.map(i=>i[0]),'LIFT PEN','SEND IT'],AXES=[[1,0],[1,1],[0,1],[1,-1]];
const HEART=(()=>{const p=[];for(let i=0;i<=60;i++){const a=i/60*6.283;p.push([R(38+13*Math.sin(a)**3),R(14-(12.5*Math.cos(a)-5*Math.cos(2*a)-2*Math.cos(3*a)-Math.cos(4*a))*.82),2])}'HI!'.split('').forEach((ch,k)=>FONT['6x13'][ch][4].forEach((v,j)=>{for(let i=0;i<6;i++)if(v>>(5-i)&1)p.push([66+k*9+i,8+j,1],[66+k*9+i,8+j,1])}));return p})();

/* ---- music ---- */
const LOOKS=['BARS','SKYLINE','WAVE','PULSE','RUNWAY'],TINT=[[[255,60,90],[255,190,40]],[[70,120,255],[80,255,200]],[[190,80,255],[255,110,180]],[[62,224,127],[210,255,90]]];
// A made-up song: 112 beats a minute with a kick, a snare, a bass line and a tune
const song=(k,t)=>{const b=t*112/60,f=b%1,s=(b+1)%2,kick=Math.exp(-f*6),sn=Math.exp(-s*7),hat=Math.exp(-(b*2%1)*6),n=Math.floor(b*2),tune=[3,5,7,5,8,7,5,3][n%8]/10,lift=.75+.25*Math.sin(b/16*6.283);return clamp((kick*Math.exp(-k*9)*1.05+sn*.55*Math.exp(-((k-.45)**2)*22)+hat*.4*Math.exp(-((k-.95)**2)*40)+.62*Math.exp(-((k-tune)**2)*70)*(1-(b*2%1)*.5)+.3*Math.exp(-((k-.18-.05*(n%4))**2)*90)+.1+.07*Math.sin(k*40+t*9))*lift,0,1)};
const loud=t=>Math.exp(-(t*112/60%1)*5);

const MON=['SUN','MON','TUE','WED','THU','FRI','SAT'];

F.push(
{id:'moon',nu:3,n:'Moon',d:'Tonight’s real moon, and how long until it’s full.',a:[['turn','Look ahead, a night at a time'],['click','Back to tonight']],demo:'.+.+.+.+.+.+.+.+.+.+.+.+.+.+..c',
 make:()=>({d:0,v:0}),step(s,dt){s.v+=(s.d-s.v)*Math.min(1,dt*6)},
 draw(s,t){const ms=NOWMS()+s.v*864e5,p=moonPhase(ms),lit=R((1-Math.cos(p*D2R))*50);starsOn(t,.35,31,22);box(0,0,32,32,'#000');bigMoon(16,15,14,p);box(35,0,93,32);
  let f=0;while(f<30&&Math.abs(moonPhase(ms+f*864e5)-180)>6.2)f++;const d=new Date(NOWMS()+s.d*864e5);text('5x7',s.d?MON[d.getDay()]+' '+CAL[d.getMonth()]+' '+d.getDate():'TONIGHT',36,0,C.a);text('5x7',lit+'%',128,0,C.d,'r');text('5x7',moonName(p),36,12,C.w);text('5x7',f?'FULL IN '+f+(f>1?' DAYS':' DAY'):'FULL TONIGHT',36,24,C.g)},
 turn(s,d){s.d=clamp(s.d+d,0,60)},click(s){s.d=0}},

{id:'planets',nu:3,n:'Planets',d:'Which planets you can see tonight, when, and which way to look. These are the real positions over home.',a:[['turn','Next planet']],demo:'..+...+...+...+...+',
 make:i=>({i:i||1,c:{}}),
 draw(s,t){const n=PLANETS[s.i],b=s.c[n]&&NOWMS()-s.c[n].at<6e4?s.c[n].b:(s.c[n]={at:NOWMS(),b:bestView(ms=>planetAt(n,ms),NOWMS(),6)}).b;starsOn(t,.3,31,18);globe(n,17,16,t);box(36,0,92,32);text('6x13',n,38,-2,C.w);
  PLANETS.forEach((_,i)=>box(109+i*4,4,2,2,i===s.i?C.a:C.l));if(!b){text('5x7','TOO NEAR THE SUN',38,13,C.d);text('5x7','HIDDEN FOR NOW',38,24,C.d);return}
  text('5x7',b.now?'UP RIGHT NOW':'UP AT '+clockAt(b.first.ms),38,13,b.now?C.g:C.a);text('5x7','LOOK '+dirOf(b.first.az)+', '+highText(b.first.alt),38,24,C.b)},
 turn(s,d){s.i=wrap(s.i+d,PLANETS.length)}},

{id:'stars',nu:3,n:'Constellations',d:'The constellations up over home tonight, star by star, with where to find each one.',a:[['turn','Next constellation'],['click','Lines on or off']],demo:'...+....+....+....c..c.+....+',
 make:()=>({i:0,t:0,l:true,L:null}),step(s,dt){s.t+=dt},
 list(s){return s.L??=SHAPES.map(q=>{const m=middle(q),b=bestView(()=>m,NOWMS(),15);return b&&{q,m,b}}).filter(Boolean).sort((a,b)=>a.b.first.ms-b.b.first.ms||b.b.first.alt-a.b.first.alt)},
 draw(s,t){const L=this.list(s),{q,m,b}=L[s.i%L.length],P=q[1].map(([r,d])=>{const x=((m[0]-r+540)%360-180),k=1/(1+cosd(d-m[1]));return[x*cosd(d),-(d-m[1])]});const X=P.map(p=>p[0]),Y=P.map(p=>p[1]),w=Math.max(...X)-Math.min(...X),h=Math.max(...Y)-Math.min(...Y),z=Math.min(50/w,27/h),ox=27-(Math.max(...X)+Math.min(...X))/2*z,oy=15.5-(Math.max(...Y)+Math.min(...Y))/2*z,S=P.map(p=>[ox+p[0]*z,oy+p[1]*z]);
  for(let i=0;i<26;i++)px(rnd(i+SHAPES.indexOf(q)*7)*56,rnd(i+44+SHAPES.indexOf(q))*32,i%3?'#1a2238':'#2c3650');if(s.l)q[2].forEach(([a,b],i)=>{const k=clamp(s.t*3-i*.45,0,1);if(k>0)line(S[a][0],S[a][1],S[a][0]+(S[b][0]-S[a][0])*k,S[a][1]+(S[b][1]-S[a][1])*k,'#31558f')});
  S.forEach(([x,y],i)=>{const tw=Math.sin(t*3+i*1.7)>-.6;px(x,y,C.w);if(tw)for(const[a,c]of[[1,0],[-1,0],[0,1],[0,-1]]){g.globalAlpha=.32;px(x+a,y+c,'#bcd0ff');g.globalAlpha=1}});
  box(58,0,70,32);text('5x7',q[0],60,1,C.w);text('5x7',b.now?'UP NOW':'UP AT '+clockAt(b.first.ms),60,13,b.now?C.g:C.a);text('5x7',dirOf(b.first.az)+' '+(b.first.alt>60?'OVERHEAD':highText(b.first.alt)),60,24,C.b)},
 turn(s,d){s.i=wrap(s.i+d,this.list(s).length);s.t=0},click(s){s.l=!s.l;s.t=0}},

{id:'station',nu:3,n:'Space station',d:'Counts down to the next time the space station is visible from home, then follows it across the sky. The pass times here are samples.',a:[['turn','The next few passes'],['click','Play the pass']],demo:'.+..-..c',
 make:()=>({i:0,k:-1}),step(s,dt){if(s.k>=0&&(s.k+=dt/9)>1.1)s.k=-1},
 draw(s,t){const p=[[134,'NW','SE',71],[231,'W','S',34],[1562,'SW','NE',58]][s.i],A=k=>[10+k*108,28-Math.sin(k*Math.PI)*p[3]/90*26];starsOn(t,.5,26,34);for(let x=0;x<128;x++)box(x,29-R(rnd(x>>2)*1.6),1,4,'#0b1020');
  if(s.k>=0){for(let i=0;i<22;i++){const k=s.k-i*.008;if(k<0||k>1)continue;const[x,y]=A(k);g.globalAlpha=1-i/22;px(x,y,i?'#8fb4ff':'#fff')}g.globalAlpha=1;if(s.k<=1){const[x,y]=A(s.k);if(t%.8<.6){px(x-1,y,'#dfe8ff');px(x+1,y,'#dfe8ff')}}text('5x7',p[1],0,21,C.d);text('5x7',p[2],128,21,C.d,'r');if(s.k<.12||s.k>.9)text('5x7',s.k<.5?'HERE IT COMES':'THERE IT GOES',64,8,C.a,'c');return}
  for(let k=0;k<=1;k+=.02){const[x,y]=A(k);px(x,y,'#2f4470')}box(20,0,88,23);text('5x7','SPACE STATION',64,0,C.b,'c');const m=p[0];text('10x20',m<60?m+'M':Math.floor(m/60)+'H'+String(m%60).padStart(2,'0'),64,5,C.w,'c');text('5x7',p[1],0,21,C.a);text('5x7',p[2],128,21,C.a,'r');for(let i=0;i<3;i++)box(59+i*4,27,2,2,i===s.i?C.a:C.l)},
 turn(s,d){s.i=clamp(s.i+d,0,2);s.k=-1},click(s){s.k=0}},

{id:'pet',nu:3,n:'Desk pet',d:'A tiny plane to look after. Keep it fueled, clean and flying, and it grows from a paper plane into a jumbo. It gets grumpy if you forget it, but it never dies. This one has already grown once.',a:[['turn','Choose fuel, wash, fly or nap'],['click','Do it']],extra:['Tap the desk',s=>{s.hop=.9;s.z=0}],demo:'..c....+..c....+..c....+..c.....e...-.-.c....-..c....c....+.+.c',auto:true,
 make:()=>({i:0,m:[.5,.45,.6,.7],xp:9,st:1,act:null,k:0,hop:0,up:0,z:0}),
 step(s,dt){s.hop=Math.max(0,s.hop-dt);s.up=Math.max(0,s.up-dt);if(s.z){s.m[3]=Math.min(1,s.m[3]+dt*.16);if(s.m[3]>=1)s.z=0}s.m=s.m.map((v,i)=>clamp(v-dt*(i===3&&s.z?0:[.009,.007,.01,.006][i]),.04,1));
  if(s.act!=null){s.k+=dt;if(s.act<3){s.m[s.act]=Math.min(1,s.m[s.act]+dt*.22);if(s.act===2){s.m[0]=Math.max(.04,s.m[0]-dt*.05)}}if(s.k>2.4){s.act=null;this.grow(s,2)}}
  if(s.bot){s.w=(s.w??1)-dt;if(s.w<0&&s.act==null&&!s.z){s.i=s.m.indexOf(Math.min(...s.m));this.click(s);s.w=4}}},
 grow(s,n){s.xp+=n;if(s.st<3&&s.xp>=PETS[s.st+1][1]){s.st++;s.up=2.6}},
 draw(s,t){const night=s.z>0;for(let y=0;y<32;y++)box(0,y,88,1,rgb(mix(night?[4,6,22]:[28,70,150],night?[16,18,46]:[120,176,226],y/31)));if(night)for(let i=0;i<16;i++)px(rnd(i)*86,rnd(i+9)*18,'#aebce8');else for(let i=0;i<3;i++){const x=wrap(i*37-t*2.2,112)-18,y=3+i*5;box(x,y,11,2,'#dcebfa');box(x+2,y-1,6,1,'#dcebfa')}
  box(0,26,88,6,night?'#151a28':'#3a4358');for(let x=2;x<88;x+=9)box(x,29,4,1,night?'#3c465e':'#e8edf6');
  let x=42,y=19-R(Math.abs(Math.sin(t*2.4))*1.4)-Math.sin(clamp(s.hop,0,.9)/.9*Math.PI)*8;const a=s.act;if(night)y=19;if(a===2){const k=s.k/2.4;x=k<.55?42+k*110:-20+(k-.55)*138;y=19-Math.sin(Math.min(1,k<.55?k/.55:(1-k)/.45)*Math.PI/2)*12}
  const low=Math.min(s.m[0],s.m[1],s.m[2])<.2;if(s.up>0){const r=(2.6-s.up)*30;for(let i=0;i<26;i++){const q=i/26*6.283;const X=42+Math.cos(q)*r,Y=17+Math.sin(q)*r*.5;if(X<88)px(X,Y,i%2?C.a:C.w)}}
  pet(x,y,s.st,{t,sleep:night,still:night,sad:low&&a==null,dirty:s.m[1]<.35&&a!==1});
  if(a===0){box(6,22,13,5,'#e0344a');box(19,24,4,3,'#ffb020');px(9,27,'#10131f');px(19,27,'#10131f');for(let i=0;i<4;i++){const k=wrap(s.k*1.3+i/4,1);px(22+k*10,22-Math.sin(k*Math.PI)*6,C.a)}}
  if(a===1)for(let i=0;i<16;i++){const k=wrap(s.k*.8+rnd(i),1);px(30+rnd(i+5)*26,24-k*16,i%3?'#dff2ff':'#8fd0ff')}
  if(a===2)for(let i=0;i<3;i++)box(x-14-i*6-rnd(i)*3,y+i*2-2,4,1,'#eaf4ff');
  if(night)for(let i=0;i<3;i++){const k=wrap(t*.4+i/3,1);g.globalAlpha=1-k;text('5x7','Z',56+R(k*12),R(12-k*12),'#aebce8');g.globalAlpha=1}
  if(s.hop>0){box(1,1,20,9,'#000');text('5x7','HI!',4,2,C.w)}if(s.up>0){const n=PETS[s.st][0];box(0,0,88,9);text('5x7',n+'!',44,1,C.a,'c')}
  box(88,0,40,32);CARE.forEach((n,i)=>{const on=i===s.i,y=i*8,v=s.m[i];if(on)box(89,y,22,8,C.a);text('5x7',n,90,y+1,on?'#000':C.d);box(113,y+3,14,2,C.l);box(113,y+3,Math.max(1,14*v),2,v<.2?RED:v<.45?C.a:C.g)})},
 turn(s,d){s.bot=false;s.i=wrap(s.i+d,4)},click(s){if(s.act!=null)return;if(s.i===3){s.z=s.z?0:1;if(s.z)this.grow(s,1);return}s.z=0;s.act=s.i;s.k=0}},

{id:'sketch',nu:3,n:'Sketchpad',d:'Draw with the knob, like an Etch A Sketch. Shake the case to erase.',a:[['turn','Draw along the line'],['click','Change direction'],['hold','Colors, lift the pen, or erase']],extra:['Shake it',s=>{s.sh=1}],demo:'.........................................................',auto:true,
 make:()=>({p:[],x:30,y:16,ax:0,c:0,up:false,h:0,m:null,sh:0,ph:null,k:0,hi:0}),
 step(s,dt){s.hi-=dt;if(s.h){s.h+=dt;if(s.h>.7){s.h=0;s.m=s.up?6:s.c}}if(s.sh>0){s.sh-=dt;if(s.sh<=0){s.p=[]}}
  if(s.bot&&!s.ph){s.b=(s.b||0)+dt*26;if(s.b<20)s.p=[];const n=Math.min(HEART.length,Math.floor(s.b));s.p=HEART.slice(0,n);if(n)[s.x,s.y]=HEART[n-1];if(s.b>HEART.length+26)this.send(s)}
  if(s.ph){s.k+=dt;const e={fold:.9,fly:1.3,sky:1.1,land:1.2,note:1.6}[s.ph],N=['fold','fly','sky','land','note','play'];if(s.ph==='play'){if(s.k*30>s.p.length+110){const b=s.bot;Object.assign(s,this.make(),{bot:b,b:0})}}else if(s.k>e){s.k=0;s.ph=N[N.indexOf(s.ph)+1]}}},
 send(s){s.m=null;if(s.p.length){s.ph='fold';s.k=0}},
 draw(s,t){const ink=(p,f)=>{for(const[x,y,c]of p)f(x,y,INK[c][1])},P=(x,y,k=1)=>{poly([[-8*k,-2*k],[9*k,-3*k],[-3*k,5*k]],x,y,'#fff');poly([[-8*k,-2*k],[2*k,0],[-3*k,5*k]],x,y,'#9fb0d8')};
  if(s.ph){const k=s.k;if(s.ph==='fold'){const q=1-k/.9;ink(s.p,(x,y,c)=>px(64+(x-64)*q,16+(y-16)*q,c))}else if(s.ph==='fly'){P(R(64+k*k*58),R(16-k*k*10));text('5x7','SENDING',0,24,C.d)}else if(s.ph==='sky'){text('5x7','MEANWHILE, ON THE',64,6,C.d,'c');text('5x7','OTHER SKYSILL...',64,17,C.d,'c')}else if(s.ph==='land'){const q=Math.min(1,k);P(R(-10+q*74),R(4+q*12));}else if(s.ph==='note'){P(18,15);text('5x7','A SKETCH FOR YOU',38,5,C.a);text('5x7','FROM LEAH',38,17,C.w)}else ink(s.p.slice(0,Math.floor(k*30)),(x,y,c)=>px(x,y,c));return}
  const j=s.sh>0?R(Math.sin(s.sh*50)*3):0;ink(s.p,(x,y,c)=>{if(s.sh>0&&rnd((x*3+y*71)%200)>s.sh)return;px(x+j,y+(s.sh>0?(1-s.sh)*6:0),c)});if(s.sh>0)return;
  if(!s.p.length&&!s.bot)text('5x7','TURN TO DRAW',64,2,C.l,'c');const on=t%.5<.3,[ax,ay]=AXES[s.ax];if(on)px(s.x,s.y,s.up?C.d:INK[s.c][1]);if(!s.bot)for(const q of[-3,-2,2,3]){g.globalAlpha=.6;px(s.x+ax*q,s.y+ay*q,'#7f8cb0');g.globalAlpha=1}
  if(s.m!=null){box(0,21,128,11);box(0,21,128,1,C.l);INK.forEach((c,i)=>{box(3+i*9,25,5,5,c[1]);if(i===s.m){box(2+i*9,24,7,1,C.w);box(2+i*9,30,7,1,C.w);box(2+i*9,24,1,7,C.w);box(8+i*9,24,1,7,C.w)}});text('5x7',s.m<6?'':'',0,0,C.w);const a=s.m===6,b=s.m===7;if(a)box(58,23,32,9,C.a);text('5x7',s.up?'DRAW':'LIFT',s.up?64:64,24,a?'#000':C.d);if(b)box(94,23,32,9,C.a);text('5x7','ERASE',98,24,b?'#000':C.d)}
  else if(s.h){box(0,30,128*Math.min(1,s.h/.7),2,C.a)}},
 turn(s,d){if(s.ph)return;s.bot=false;if(s.m!=null){s.m=wrap(s.m+d,8);return}const[ax,ay]=AXES[s.ax],put=()=>{if(!s.up)s.p.push([s.x,s.y,s.c])};if(!s.p.length)put();for(let i=0;i<2;i++){const x=s.x+ax*d,y=s.y+ay*d;if(x<0||x>127||y<0||y>31)break;s.x=x;s.y=y;put()}},
 click(s){if(s.ph){Object.assign(s,this.make());return}s.bot=false;if(s.m!=null){if(s.m<6){s.c=s.m;s.up=false;s.m=null}else if(s.m===6){s.up=!s.up;s.m=null}else{s.sh=1;s.m=null}return}s.ax=(s.ax+1)%4},hold(s){if(!s.ph&&s.m==null){s.bot=false;s.h=.01}},release(s){s.h=0},back(s){if(s.m!=null){s.m=null;return true}}},

{id:'music',nu:3,n:'Music visualizer',d:'The display would listen through its microphones and dance to whatever is playing. Nothing is recorded. This mock plays a made-up song with no sound.',a:[['turn','Change the style'],['click','Change the colors']],demo:'....+.....+.....c...+.....+.....c...+',
 make:()=>({i:0,c:0,hi:0,pk:Array(32).fill(0)}),step(s,dt){s.hi-=dt;s.q=(s.q||0)+dt;s.pk=s.pk.map((v,i)=>Math.max(song(i/31,s.q),v-dt*.7))},
 draw(s,t){const q=s.q||t,[A,B]=TINT[s.c],col=(k,l=1)=>rgb(mix(A,B,clamp(k,0,1)).map(v=>v*l));
  if(s.i===0)for(let i=0;i<32;i++){const h=R(song(i/31,q)*30);for(let y=0;y<h;y++)box(i*4,31-y,3,1,col(y/26));box(i*4,31-R(s.pk[i]*30),3,1,'#fff')}
  else if(s.i===1){for(let y=0;y<32;y++)box(0,y,128,1,rgb([4+y*.5,5+y*.3,18+y*.9]));for(let i=0;i<16;i++){const h=5+R(song(i/15,q)*26);box(i*8,32-h,7,h,'#0c1024');for(let y=33-h;y<31;y+=2)for(let x=1;x<6;x+=2)px(i*8+x,y,rnd(i*9+x+y*5)>.2?col((32-y)/28):'#1c2444');if(i%5===2){box(i*8+3,30-h,1,2,'#56607c');px(i*8+3,29-h,loud(q)>.5?RED:'#4a1a22')}}}
  else if(s.i===2)for(let w=2;w>=0;w--)for(let x=0;x<128;x++){const k=x/127,e=Math.sin(k*Math.PI),y=15.5+Math.sin(k*(9+w*4)+q*(5+w))*e*(3+11*song(.12+w*.28,q))+Math.sin(k*31-q*11)*e*3*song(.8,q);g.globalAlpha=1-w*.3;px(x,y,col(k*.7+w*.25));g.globalAlpha=.35-w*.08;px(x,y+1,col(k));px(x,y-1,col(k));g.globalAlpha=1}
  else if(s.i===3){const b=q*112/60;for(let i=0;i<5;i++){const a=(b%1)+i,r=a*15,l=Math.max(0,1-a/4.6);for(let n=0;n<110;n++){const z=n/110*6.283,w=song(Math.abs(Math.sin(z*1.5)),q)*2;px(64+Math.cos(z)*(r+w)*1.3,16+Math.sin(z)*(r+w)*.8,col(i/4,l))}}disc(64,16,2+R(loud(q)*4),col(1))}
  else{for(let y=0;y<12;y++)box(0,y,128,1,rgb([6+y*2,6+y,26+y*2]));box(0,12,128,20,'#090b12');for(let i=0;i<12;i++){const k=wrap(i/12+q*.35,1),e=k**2.4,y=12+e*19,l=song(i/11,q);for(const d of[-1,1]){const x=64+d*(3+e*60);box(x-(e>.5?1:0),y,e>.5?3:1,e>.6?2:1,col(l*1.2,.25+.75*l))}if(i%2)box(64-e*3,y,1+e*6,1,rgb([90+120*loud(q),90+120*loud(q),120+120*loud(q)]))}const h=loud(q);sprite(64,R(6-h*2),h>.6?C.w:'#aeb9d6')}
  if(s.hi>0){const n=LOOKS[s.i];box(0,0,width('5x7',n)+3,9);text('5x7',n,1,1,C.w)}},
 turn(s,d){s.i=wrap(s.i+d,LOOKS.length);s.hi=1.1},click(s){s.c=(s.c+1)%TINT.length}}
);

MENU.push({n:'Sky',items:[['Moon','moon'],['Planets','planets'],['Constellations','stars'],['Space station','station']],icon(t){for(let a=0;a<60;a++){const q=a/60*6.283,s=Math.sin(q);if(s<0)px(18+Math.cos(q)*13,10+s*4-Math.cos(q)*3,'#d9c08a')}disc(18,10,6,'#ffb878');box(13,9,11,1,'#d98a50');box(13,12,11,1,'#d98a50');for(let a=0;a<60;a++){const q=a/60*6.283,s=Math.sin(q);if(s>=0)px(18+Math.cos(q)*13,10+s*4-Math.cos(q)*3,'#ffe3a0')}}},
{n:'Play',items:[['Desk pet','pet'],['Sketchpad','sketch'],['Music visualizer','music',undefined,'Music']],icon(t){pet(18,10+R(Math.sin(t*3)),2,{t})}});
