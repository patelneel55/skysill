// Each feature: make() returns fresh state, draw(s,t) paints it, and the
// input handlers change it. turn/hturn get +1 or -1. back() returns true if it
// used the button press; otherwise a press returns to the automatic display.
const R=Math.round,clamp=(v,a,b)=>Math.max(a,Math.min(b,v)),wrap=(v,n)=>(v%n+n)%n;
const box=(x,y,w,h,c='#000')=>{g.fillStyle=c;g.fillRect(R(x),R(y),R(w),R(h))};
const pick=(s,x,y,on,c=C.a)=>{const w=width('5x7',s);if(on)box(x-1,y-1,w+2,9,c);text('5x7',s,x,y,on?'#000':C.d);return x+w+6};
const dirs=['N','NE','E','SE','S','SW','W','NW'],dirOf=b=>dirs[R(b/45)%8];
const hm=m=>(m=R(m))>=60?Math.floor(m/60)+'H'+String(m%60).padStart(2,'0'):m+'M';
const clock12=m=>{m=wrap(R(m),1440);const h=Math.floor(m/60);return(h%12||12)+':'+String(m%60).padStart(2,'0')+(h<12?'A':'P')};
const rnd=n=>{const v=Math.sin(n*127.1)*43758.5453;return v-Math.floor(v)};

// Sample overhead traffic: callsign, type, from, to, altitude, miles, bearing, airline, family, colour, mph
const AIR=[['DL1187','A321','ATL','BOS','31,200',3.1,310,'DELTA','narrow','#e0344a',512],['B6402','A320','MCO','JFK','11,400',5.4,95,'JETBLUE','narrow','#2f6bff',338],['LH411','A350','JFK','MUC','8,900',7.8,200,'LUFTHANSA','wide','#ffb020',402],['FX1440','B763','MEM','EWR','6,300',9.2,30,'FEDEX','wide','#a05cff',290],['9K55','ATR42','BOS','ACK','4,100',13,140,'CAPE AIR','prop','#3ee07f',190],['UA5521','E175','IAD','LGA','14,800',17,255,'UNITED EX','regional','#6db7ff',365]];

function radar(t,range,sel,list){const X=15,Y=15.5;for(let k=0;k<96;k++){const a=k/96*6.283;px(X+Math.cos(a)*15,Y+Math.sin(a)*15,'#1f5a3c');if(k%4===0)px(X+Math.cos(a)*7.5,Y+Math.sin(a)*7.5,'#1f5a3c')}
 const sw=t*1.3%6.283;for(let j=0;j<18;j++){const a=sw-j*.045;g.fillStyle='rgba(62,224,127,'+.45*(1-j/18)+')';for(let q=1;q<15;q++)g.fillRect(R(X+Math.cos(a)*q),R(Y+Math.sin(a)*q),1,1)}
 list.forEach((a,i)=>{const b=(a[6]-90)*Math.PI/180,x=X+Math.cos(b)*a[5]/range*14,y=Y+Math.sin(b)*a[5]/range*14;if(i===sel){for(const[d,e]of[[1,0],[-1,0],[0,1],[0,-1]])px(x+d,y+e,C.a)}px(x,y,i===sel?'#fff':C.b)})}


const CITY=[['PHOENIX','','America/Phoenix'],['NEWARK','LEAH','America/New_York'],['SEATTLE','','America/Los_Angeles'],['BOSTON','MAYA','America/New_York'],['LONDON','ARJUN','Europe/London'],['TOKYO','','Asia/Tokyo']];
const minsIn=(z,d=new Date())=>{const p=new Intl.DateTimeFormat('en-US',{timeZone:z,hour:'2-digit',minute:'2-digit',hourCycle:'h23'}).formatToParts(d),v=k=>+p.find(x=>x.type===k).value;return v('hour')*60+v('minute')};
const QUIZ=[['DELTA',['#e0344a','#2447a8','#ff8a94'],['KLM','DELTA','QANTAS']],['KLM',['#2aa7ff','#ffffff','#1466c8'],['KLM','UNITED','FEDEX']],['SOUTHWEST',['#2f55ff','#ff3a3a','#ffc020'],['DELTA','UNITED','SOUTHWEST']],['LUFTHANSA',['#1f3aa0','#ffb020','#ffb020'],['JETBLUE','LUFTHANSA','KLM']],['FEDEX',['#7a35e8','#7a35e8','#ff7a1a'],['FEDEX','DELTA','SOUTHWEST']]];

// The plane being followed, shared so it also shows up among the normal screens.
let followed=null;
const secs=()=>performance.now()/1000;
const AIR4=AIR.slice(0,4),tails={};
function follow1(f,t,v){const a=f.a,p=Math.min(.97,.55+(secs()-f.t)*.004),im=tails[a[0]]=tails[a[0]]||tail(24,[a[9],'#ffffff','#30406a']);g.drawImage(im,0,4);text('5x7',a[0],28,0,C.w);text('5x7',a[1],128,0,C.b,'r');text('6x13',a[2],28,8,C.w);text('6x13',a[3],128,8,C.w,'r');bar(52,102,14,p);
 text('5x7',[R(a[5]+(secs()-f.t)*2.3)+' MILES FROM YOU',a[4]+' FT',a[10]+' MPH','LANDS IN '+hm((1-p)*120)][v],28,24,[C.g,C.a,C.b,C.g][v])}
const P0=.6,screens=()=>[['EVERYONE',t=>sAll(P0,t)],['FLIGHT',t=>sFlight(P0,t)],['MAP',()=>sMap(P0)],['AIRCRAFT',t=>sPlane(P0,t)],['FLIGHT DECK',()=>sDeck(P0)],['COCKPIT',t=>cockpit(INS(.5+t*.004))],['THIS PLANE',t=>planeDay(DAYS[0],2,t)],...(followed?[['FOLLOWING',t=>follow1(followed,t,R(t/3)%4)]]:[]),['OVERHEAD',t=>sOver(P0,t)]];

const F=[
{id:'controls',set:1,n:'Live flights',d:'The normal display. It changes screens by itself until you turn the knob, then stays where you leave it. A plane you follow joins the screens here.',
 a:[['turn','Move through the screens'],['click','Let it change by itself again, or choose a plane from Overhead'],['hturn','Brightness, on any screen']],extra:['Show a cancelled flight',s=>s.alert=true],demo:'m..+..+..c..+..m..m...+.+..b.b.b.B.B.B',
 make:()=>({i:0,auto:true,alert:false,k:.4}),
 step(s,dt){if(s.auto&&!s.alert){s.k+=dt;if(s.k>5){s.k=0;s.i=(s.i+1)%screens().length}}},
 draw(s,t){if(s.alert){if(t%1<.65){box(0,0,128,1,'#ff4d4d');box(0,31,128,1,'#ff4d4d');box(0,0,1,32,'#ff4d4d');box(127,0,1,32,'#ff4d4d')}text('5x7','MAYA  SEA-BOS',64,3,C.a,'c');text('6x13','AS386 CANCELLED',64,9,C.w,'c');text('5x7','PRESS TO DISMISS',64,22,C.d,'c');return}
  const S=screens();s.i%=S.length;S[s.i][1](t);if(s.auto&&s.k<.35&&s.k>0){const x=R(s.k/.35*128);box(x,0,128-x,32);box(x,0,1,32,C.a)}
  if(s.show>t){box(0,22,128,10);text('5x7',s.auto?'AUTOMATIC':S[s.i][0],0,24,s.auto?C.g:C.w);S.forEach((_,i)=>box(128-S.length*4+i*4,27,2,2,i===s.i?C.a:C.l))}},
 turn(s,d,t){if(s.alert)return;s.auto=false;s.i=wrap(s.i+d,screens().length);s.show=t+1.1},
 click(s,t){if(s.alert)return;if(screens()[s.i][0]==='OVERHEAD')return'follow';s.auto=true;s.k=.4;s.show=t+1.1},
 back(s){if(s.alert){s.alert=false;return true}}},

{id:'follow',set:1,n:'Follow a plane',d:'Scroll through the planes on the radar, then hold the knob on one to follow it. It stays with you for the rest of its flight, even after it leaves your sky.',
 a:[['turn','Choose a plane, or see more about the one you follow'],['hold','Follow it. Hold again to stop']],demo:'+..+..h...+..+..+..h',
 make:()=>({i:0,h:0,v:0,msg:0,on:followed}),
 step(s,dt){if(s.msg>0)s.msg-=dt;if(s.h){s.h+=dt;if(s.h>.95){s.h=0;s.v=0;s.on=s.on?null:{a:AIR4[s.i],t:secs()};if(!s.pre)followed=s.on;s.msg=1.3}}},
 draw(s,t){const f=s.on;
  if(s.msg>0){const k=1.3-s.msg;for(let i=0;i<30;i++){const a=i/30*6.283,r=k*60;px(64+Math.cos(a)*r,15+Math.sin(a)*r*.4,f?C.g:C.d)}const m=f?'FOLLOWING':'STOPPED',n=f?f.a[0]:'FOLLOWING';box(30,2,68,24);text('5x7',m,64,3,f?C.g:C.d,'c');text('6x13',n,64,12,C.w,'c');return}
  if(f)follow1(f,t,s.v);else{const a=AIR4[s.i];radar(t,10,s.i,AIR4);text('6x13',a[0],36,-2,C.w);text('5x7',a[1],128,1,C.b,'r');text('5x7',a[2]+'-'+a[3],36,13,C.w);text('5x7',(s.i+1)+'/'+AIR4.length,128,13,C.d,'r');text('5x7',a[4]+'FT',36,24,C.a);text('5x7',R(a[5])+'MI '+dirOf(a[6]),128,24,C.g,'r')}
  if(s.h){const x=f?28:36;box(x-1,22,130-x,10);text('5x7',f?'HOLD TO STOP':'HOLD TO FOLLOW',x,22,C.w);box(x,30,(128-x)*Math.min(1,s.h/.95),2,f?'#ff4d4d':C.g)}},
 turn(s,d){if(s.on)s.v=wrap(s.v+d,4);else s.i=wrap(s.i+d,AIR4.length)},hold(s){if(!(s.msg>0))s.h=.01},release(s){s.h=0}},

{id:'timer',set:2,n:'Desk timer',d:'Your focus session is a flight. The plane takes off when you start and lands when time’s up. Here, one second is one minute.',
 a:[['turn','Set the minutes'],['click','Start or pause']],demo:'-.-.-.-.c',
 make:()=>({m:25,left:25,run:false}),step(s,dt){if(s.run){s.left-=dt;if(s.left<=0){s.left=0;s.run=false;s.done=0}}if(s.done!=null)s.done+=dt},
 draw(s,t){const p=s.m?1-s.left/s.m:0,S=R(s.left*60);if(s.done!=null){text('6x13','YOU’VE LANDED'.replace('’',"'"),64,3,C.w,'c');text('5x7',s.m+' MIN OF FOCUS',64,17,C.g,'c');const r=s.done%2*40;for(let i=0;i<40;i++){const a=3.14+i/40*3.14,x=118+Math.cos(a)*r,y=30+Math.sin(a)*r*.5;if(y>26||x>112)px(x,y,C.g)}}
  else{text('10x20',String(Math.floor(S/60)).padStart(2,'0')+':'+String(S%60).padStart(2,'0'),64,-2,C.w,'c');text('5x7',s.run?'':p>0?'PAUSED':'SET',0,1,C.a)}
  box(0,31,128,1,'#2c3448');for(let x=2;x<128;x+=6)box(x,31,3,1,'#5b657b');if(s.done==null)for(let x=4;x<=124;x++){const q=(x-4)/120,h=Math.min(1,Math.min(q,1-q)*5)*9;if(q<=p)px(x,29-h,C.a);else if(x%3===0)px(x,29-h,C.l)}
  const q=s.done!=null?1:p,h=Math.min(1,Math.min(q,1-q)*5)*9,x=clamp(4+120*q,3,124);if(s.done==null)box(x-4,27-h,9,5);mini(R(x),R(29-h),C.w)},
 turn(s,d){if(s.run)return;s.done=null;s.m=clamp(s.m+d*5,5,95);s.left=s.m},click(s){if(s.done!=null){s.done=null;s.left=s.m}s.run=!s.run}},

{id:'world',set:2,n:'World clock',d:'The local time wherever your people are. These are real times right now. Click, then turn, to find a good hour to call.',
 a:[['turn','Next city, or shift the hour'],['click','Plan a call']],demo:'+..+..+..c.+.+.+',
 make:()=>({i:4,plan:false,h:0}),
 draw(s,t){const c=CITY[s.i],m=wrap(minsIn(c[2])+s.h*60,1440),day=m>=390&&m<1140;const f=day?(m-390)/750:wrap(m-1140,1440)/690,x=R(84+f*40),y=R(20-Math.sin(f*Math.PI)*7);
  g.fillStyle=day?'#0e2f66':'#070b1c';g.fillRect(80,9,48,15);if(!day)for(let i=0;i<9;i++)px(81+rnd(i)*46,10+rnd(i+40)*11,rnd(i+R(t))>.3?'#7f8cb0':'#38425e');
  for(let a=-3;a<=3;a++)for(let b=-3;b<=3;b++)if(a*a+b*b<10&&!( !day&&(a-2)**2+(b+1)**2<5)&&y+b<24&&y+b>8)px(x+a,y+b,day?'#ffc020':'#dfe6ff');box(80,24,48,1,day?'#3ee07f':'#1f5a3c');
  text('5x7',c[0],0,0,C.b);text('5x7',c[1],128,0,C.a,'r');text('10x20',clock12(m),0,6,C.w);const ok=m>=540&&m<1290;text('5x7',s.plan?(s.h?(s.h>0?'+':'')+s.h+'H ':'NOW ')+(ok?'GOOD TO CALL':'PROBABLY ASLEEP'):day?'DAYTIME':'NIGHT',0,25,s.plan?(ok?C.g:C.a):C.d)},
 turn(s,d){if(s.plan)s.h=clamp(s.h+d,-12,12);else s.i=wrap(s.i+d,CITY.length)},click(s){s.plan=!s.plan;s.h=0}},

{id:'land',set:2,n:'Land the plane',d:'Follow the dotted path down to the runway. The knob is your height, and a gentle last few feet scores best.',
 a:[['turn','Climb or descend'],['click','Start, or fly again']],demo:'c',auto:true,
 make:()=>({st:0,x:4,y:4,ty:4,e:0,n:0,vy:0}),
 path:x=>4+clamp((x-14)/82,0,1)*24,
 step(s,dt,demo){if(s.st!==1)return;s.x+=dt*11;if(demo||s.bot)s.ty=this.path(s.x+3)+Math.sin(s.x*.3)*.6;const o=s.y;s.y+=(s.ty-s.y)*Math.min(1,dt*7);s.vy=s.vy*.9+(s.y-o)/dt*.1;s.e+=Math.abs(s.y-this.path(s.x));s.n++;
  if(s.y>=27.4){s.st=2;if(s.x<88)s.r=['TOO LOW','SHORT OF THE RUNWAY',0];else{const q=clamp(R(100-s.e/s.n*14-Math.max(0,s.vy-3)*4),5,100);s.r=[q>88?'BUTTER!':q>65?'NICE LANDING':'FIRM LANDING','SCORE '+q,q]}}else if(s.x>124){s.st=2;s.r=['GO AROUND','MISSED THE RUNWAY',0]}},
 draw(s,t){for(let i=0;i<16;i++)px(rnd(i)*128,rnd(i+20)*20,'#3a4560');for(let x=0;x<86;x++)box(x,30-R(rnd(x>>2)*1.6),1,3,'#17452d');box(86,29,42,3,'#30384c');for(let x=88;x<128;x+=6)box(x,30,3,1,'#fff');for(let x=86;x<128;x+=5)px(x,28,(R(t*4)+x)%3?'#5a4510':C.a);
  if(s.st===2){box(12,3,104,21);text('6x13',s.r[0],64,2,s.r[2]?C.g:C.a,'c');text('5x7',s.r[1],64,15,C.w,'c');return}
  for(let x=14;x<98;x+=4)px(x,this.path(x),C.b);if(!s.st){text('6x13','CLICK TO FLY',76,1,t%1.2<.8?C.w:C.d,'c')}else text('5x7',Math.max(0,R((28-s.y)*40))+'FT',128,0,C.a,'r');sprite(R(s.x)+2,R(s.y),C.w)},
 turn(s,d){s.bot=false;s.ty=clamp(s.ty+d*-1.6,0,29)},click(s){const b=s.bot;Object.assign(s,this.make(),{st:1,bot:b})}},

{id:'tails',set:2,n:'Guess the tail',d:'Name the airline from its colours. The tails are simplified color patterns, not real logos.',
 a:[['turn','Choose an answer'],['click','Lock it in']],demo:'+..c...+.c',
 make:()=>({q:0,o:0,res:null,k:0,streak:3,im:{}}),step(s,dt){if(s.res!=null&&(s.k+=dt)>1.7){s.res=null;s.k=0;s.q=(s.q+1)%QUIZ.length;s.o=0}},
 draw(s,t){const q=QUIZ[s.q];s.im[s.q]=s.im[s.q]||tail(32,q[1]);g.drawImage(s.im[s.q],0,0);q[2].forEach((n,i)=>{const y=1+i*8,ok=n===q[0];pick(n,42,y,s.res!=null?(ok||i===s.o):i===s.o,s.res!=null?(ok?C.g:'#ff4d4d'):C.a)});text('5x7','STREAK '+s.streak,128,25,C.b,'r');if(s.res!=null)text('5x7',s.res?'YES!':'NOPE',42,25,s.res?C.g:'#ff4d4d')},
 turn(s,d){if(s.res==null)s.o=wrap(s.o+d,3)},click(s){if(s.res!=null)return;s.res=QUIZ[s.q][2][s.o]===QUIZ[s.q][0];s.k=0;s.streak=s.res?s.streak+1:0}},

{id:'scenes',set:2,n:'Ambient scenes',d:'Something calm to leave running when the sky is quiet.',
 a:[['turn','Change the scene'],['click','Show or hide the time'],['hturn','Brightness']],demo:'+....+....+....c',
 make:x=>({i:x||0,c:false}),
 draw(s,t){if(s.i>2)SCENE[s.i-3](t);else if(s.i===0){for(let y=0;y<32;y++)box(0,y,128,1,`rgb(${2+y*.5},${3+y*.7},${14+y*1.3})`);for(let i=0;i<60;i++){const b=.35+.65*Math.abs(Math.sin(t*.6*(.4+rnd(i+7))+i));g.globalAlpha=b;px(rnd(i)*128,rnd(i+99)*25,i%7?'#cfdcff':'#ffd9a0')}g.globalAlpha=1;const x=(t*7)%150-10,y=12-x*.05;px(x,y,'#fff');if(t%1<.15)px(x-2,y,'#ff3030');if(t%1.3<.1)px(x+1,y,'#3ee07f');for(let x=0;x<128;x++)box(x,29-R(Math.sin(x*.07)*1.5+Math.sin(x*.19)),1,6,'#03060c')}
  else if(s.i===1){for(let y=0;y<32;y++){const k=y/31;box(0,y,128,1,`rgb(${R(60+195*k)},${R(30+95*k)},${R(110-50*k)})`)}for(let i=0;i<7;i++){const w=20+rnd(i)*22,x=wrap(rnd(i+3)*170+t*(1.5+i*.7),170)-40,y=5+i*4;g.globalAlpha=.85;const c=['#ffc9a8','#ff9d8a','#e27a92'][i%3];box(x,y,w,2,c);box(x+4,y-1,w*.6,1,c);box(x+3,y+2,w*.7,1,'#8a4a80');g.globalAlpha=1}}
  else{for(let y=0;y<17;y++){const k=y/16;box(0,y,128,1,`rgb(${R(14+120*k*k)},${R(16+44*k*k)},${R(52+20*k)})`)}box(0,17,128,15,'#07090f');for(let i=0;i<9;i++){const k=wrap(i/9+t*.05,1),e=k*k*k,y=17+e*15;for(const d of[-1,1])px(64+d*(2+e*50),y,C.a);if(i%2)box(64-e*2,y,1+e*4,1,'#dfe6ff')}for(let i=0;i<14;i++)px(i*9.7+2,17,i%3?'#ff4d4d':C.g);const k=(t%9)/9;if(k<.85){const y=2+k*17;px(64,y,'#fff');box(63-k*2,y,1,1,'#fff');px(65+k*2,y,'#fff')}}
  if(s.c){const v=clock12(minsIn(undefined));text('5x7',v,127,1,'#000','r');text('5x7',v,126,0,C.w,'r')}},
 turn(s,d){s.i=wrap(s.i+d,3+SCENE.length)},click(s){s.c=!s.c}}
];
// The menu: four folders, each with an animated icon. Items are [name, mode, option].
const MENU=[
{n:'Flights',items:[['Live flights','controls'],['Follow a plane','follow']],icon(t){for(let i=0;i<3;i++)px(3+wrap(i*11-t*9,32),4+i*6,'#3a4a6e');sprite(18,10+R(Math.sin(t*2)*.8),C.b)}},
{n:'Clocks',items:[['Desk timer','timer'],['World clock','world']],icon(t){for(let k=0;k<60;k++){const a=k/60*6.283;px(18+Math.cos(a)*9,10+Math.sin(a)*9,C.g)}for(let q=0;q<7;q++)px(18+Math.sin(t)*q,10-Math.cos(t)*q,C.w);for(let q=0;q<5;q++)px(18+q,10,C.w)}},
{n:'Games',items:[['Land the plane','land'],['Guess the tail','tails']],icon(t){['...###.......###...','..#################.','.###################','.###.############o##','###...#########o####','####.############o##','####################','######........######','#####..........#####','.###............###.'].forEach((r,y)=>[...r].forEach((v,x)=>{if(v!=='.')px(8+x,5+y,v==='o'?(t%1<.5?C.w:C.a):'#ff5a7d')}))}},
{n:'Scenes',items:[['Night sky','scenes',0],['Sunset clouds','scenes',1],['Runway at dusk','scenes',2]],icon(t){for(let y=-5;y<=5;y++)for(let x=-5;x<=5;x++)if(x*x+y*y<28&&(x-3)**2+(y+2)**2>=20)px(17+x,9+y,'#ffe3a0');[[7,4],[27,6],[25,15],[9,16],[30,12]].forEach(([x,y],i)=>px(x,y,Math.sin(t*2+i*2)>-.2?C.w:'#3a4560'))}}];
// m.g is the open folder, or null at the top level. m.i and m.j are the highlighted folder and item.
function drawMenu(m,t){const top=m.g==null,L=top?MENU.map(x=>x.n):MENU[m.g].items.map(x=>x[3]||x[0]),n=top?m.i:m.j;MENU[m.i].icon(t);text('5x7',top?'MENU':MENU[m.g].n.toUpperCase(),18,24,top?C.d:C.a,'c');
 for(let k=-1;k<=1;k++){const v=L[n+k];if(!v)continue;const u=v.toUpperCase();if(k)text('5x7',u,43,k<0?0:24,'#5a6580');else{box(40,9,88,13,C.a);text('6x13',u,43,8,'#000');if(top)for(let q=0;q<4;q++)box(120+q,12+q,1,7-q*2,'#000')}}}
