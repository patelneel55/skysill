// The countdown, the sunrise alarm, three games and more scenes. Same shape as features.js: make, step, draw and the inputs.
const rgb=a=>`rgb(${R(a[0])},${R(a[1])},${R(a[2])})`,mix=(a,b,k)=>a.map((v,i)=>v+(b[i]-v)*k);
const shadow=(f,s,x,y,c,al)=>{for(const[a,b]of[[1,0],[-1,0],[0,1],[0,-1]])text(f,s,x+a,y+b,'#000',al);text(f,s,x,y,c,al)};
const art=(rows,x,y,pal)=>rows.forEach((r,j)=>[...r].forEach((v,i)=>pal[v]&&px(x+i,y+j,pal[v])));
const disc=(x,y,r,c)=>{for(let a=-Math.ceil(r);a<=r;a++)for(let b=-Math.ceil(r);b<=r;b++)if(a*a+b*b<=r*r+r*.8)px(x+a,y+b,c)};
const RED='#ff4d4d',nowMin=()=>{const d=new Date();return d.getHours()*60+d.getMinutes()+d.getSeconds()/60};
// The sky through a day: [minute, top, horizon]
const SKYDAY=[[0,[2,3,14],[8,12,34]],[290,[4,6,24],[24,22,56]],[345,[24,22,78],[190,78,64]],[385,[52,86,168],[255,172,84]],[450,[36,104,214],[150,198,240]],[1020,[32,96,206],[150,196,236]],[1090,[60,66,150],[255,150,66]],[1135,[28,20,76],[186,60,78]],[1190,[5,7,26],[26,22,58]],[1440,[2,3,14],[8,12,34]]];
const skyAt=m=>{m=wrap(m,1440);const i=SKYDAY.findIndex((k,j)=>m<SKYDAY[j+1][0]),a=SKYDAY[i],b=SKYDAY[i+1],k=(m-a[0])/(b[0]-a[0]);return[mix(a[1],b[1],k),mix(a[2],b[2],k)]};
const paintSky=([a,b],h=32)=>{for(let y=0;y<h;y++)box(0,y,128,1,rgb(mix(a,b,(y/(h-1))**1.3)))};
const starsOn=(t,k,h=22,n=46)=>{for(let i=0;i<n;i++){g.globalAlpha=clamp(k*(.35+.65*Math.abs(Math.sin(t*.6*(.4+rnd(i+7))+i))),0,1);px(rnd(i)*128,rnd(i+99)*h,i%7?'#cfdcff':'#ffd9a0')}g.globalAlpha=1};

/* ---- scenes that live with Night sky, Sunset clouds and Runway at dusk ---- */
const drops=[...Array(26)].map((_,i)=>({x:rnd(i+5)*128,o:rnd(i+60)*9,v:3+rnd(i+31)*9}));
// Like rnd, but quick for the thousand numbers each frame of the city needs.
const shuf=n=>{n=Math.imul(n^n>>>15,0x2c1b3c6d);n=Math.imul(n^n>>>12,0x297a2d39);return((n^n>>>15)&65535)/65536};
const SCENE=[
t=>{box(0,0,128,32,'#030617');starsOn(t,.7,18);for(let x=0;x<128;x++){const a=Math.sin(x*.045+t*.22)+Math.sin(x*.11-t*.31)*.6,b=.5+.5*Math.sin(x*.075-t*.4+Math.sin(t*.13)*2),base=19+a*2.6,h=9+b*9;for(let y=0;y<h;y++){const k=y/h,s=(1-k)**1.3*(.25+.75*b)*(y<1?.6:1);g.globalAlpha=clamp(s*(.8+.2*Math.sin(x*.9+t)),0,1);px(x,base-y,rgb(mix([54,255,140],[170,70,255],k*1.15)))}}g.globalAlpha=1;
 for(let x=0;x<128;x++){const h=3+Math.abs(Math.sin(x*.052+1)*5)+Math.abs(Math.sin(x*.17)*2);box(x,32-h,1,h,'#02040b')}},
t=>{paintSky([[5,7,26],[40,26,66]]);starsOn(t,.6,12,26);disc(20,6,3,'#ffe9b8');const x=wrap(t*6,170)-20;px(x,5,'#fff');if(t%1<.15)px(x-2,5,RED);
 for(let b=0,X=0;X<128;b++){const w=7+R(rnd(b+11)*8),h=9+R(rnd(b+70)*16);box(X,32-h,w,h,b%2?'#0b0f22':'#0f1429');for(let y=34-h;y<31;y+=2)for(let q=X+1;q<X+w-1;q+=2){const n=q*37+y*101,on=shuf(n+Math.floor(t*.12+shuf(n)*9)*7919)>.52;if(on)px(q,y,shuf(n+3)>.8?'#8fc4ff':'#ffc35c')}if(h>21){box(X+(w>>1),29-h,1,3,'#26304e');if(t%1.6<.8)px(X+(w>>1),29-h,RED)}X+=w}},
t=>{box(0,0,128,32,'#05070f');[[12,20,5,'#ff9a3c'],[30,24,4,'#ff4d4d'],[47,18,6,'#ffc35c'],[66,23,4,'#5aa9ff'],[83,19,5,'#ff9a3c'],[99,24,4,'#3ee07f'],[116,18,6,'#ffc35c']].forEach(([x,y,r,c],i)=>{g.globalAlpha=.2+.06*Math.sin(t*.7+i);disc(x,y,r,c);g.globalAlpha=.3;disc(x,y,r-2,c)});g.globalAlpha=1;
 drops.forEach((d,i)=>{const k=(t*d.v*.6+d.o*9)%60,stop=Math.min(k,8+d.o*2),y=stop+Math.max(0,k-26)*1.6-3;if(y>34)return;const x=d.x+Math.sin(y*.5+i)*.8;if(k>26)for(let q=1;q<7;q++){g.globalAlpha=.32*(1-q/7);px(x,y-q,'#9fc0ff')}g.globalAlpha=.9;px(x,y,'#e6f0ff');g.globalAlpha=.5;px(x,y-1,'#a9c4f5')});g.globalAlpha=1}
];

/* ---- countdown ---- */
const LABELS=['TRIP','BIRTHDAY','VISIT','HOLIDAY','BIG DAY'],CAL=['JAN','FEB','MAR','APR','MAY','JUN','JUL','AUG','SEP','OCT','NOV','DEC'];
const ICON={BIRTHDAY:[['...y.y.y.','...w.w.w.','..ppppppp','..wpwpwpw','..ppppppp','..ppppppp'],{y:'#ffc020',w:'#fff',p:'#ff6fa0'}],VISIT:[['....a....','...aaa...','..aaaaa..','.aaaaaaa.','..wwbww..','..wwbww..'],{a:'#ff6a4d',w:'#e8edf6',b:'#8a5a2a'}],TRIP:[['.gg.gg...','g.ggg.g..','..gbg....','...b.....','...b.....','..yyyyy..'],{g:'#3ee07f',b:'#b8763a',y:'#ffd479'}],HOLIDAY:[['....y....','....g....','...ggg...','..ggrgg..','.grggggg.','....b....'],{y:'#ffc020',g:'#2fbf6a',r:'#ff4d4d',b:'#b8763a'}],'NEW YEAR':[['.y..r..b.','..y.r.b..','...yrb...','.ggg.ggg.','...brp...','..b.r.p..'],{y:'#ffc020',r:'#ff4d4d',b:'#6db7ff',g:'#3ee07f',p:'#c07aff'}],'BIG DAY':[['....y....','...yyy...','yyyyyyyyy','..yyyyy..','..yy.yy..','.y.....y.'],{y:'#ffc020'}]};
const dayIn=n=>{const d=new Date();return new Date(d.getFullYear(),d.getMonth(),d.getDate()+n)},daysTo=d=>R((d-dayIn(0))/864e5);

/* ---- fireworks ---- */
const SPARK=[['MIXED',null],['GOLD','#ffc84a'],['RED','#ff4538'],['GREEN','#3ee07f'],['BLUE','#5a9dff'],['VIOLET','#c46bff'],['WHITE','#ffffff']];
const shell=(s,x)=>{const c=s.c?SPARK[s.c][1]:SPARK[1+Math.floor(Math.random()*6)][1];s.fx.push({x:x??16+Math.random()*96,y:31,to:6+Math.random()*7,c,k:0,up:true,kind:Math.floor(Math.random()*3),r:Math.random()*6})};

/* ---- air traffic control ---- */
const CALLS=['DL42','UA88','B617','AA9','WN31','FX5','BA11','AF6','LH40','EK2'],FIX=[80,16];
const inbound=(s,first)=>{const i=s.n++;s.p.push({n:CALLS[i%CALLS.length],a:first??Math.random()*6.28,r:Math.random()<.5?0:1,f:first==null?1:.75+Math.random()*.25,v:i%4===3?9:13,x:0,y:0,h:0,ok:0})};
const orbit=p=>[38+Math.cos(p.a)*(p.r?34:20),15.5+Math.sin(p.a)*(p.r?13.5:7)];

/* ---- guess the route ---- */
const MAPQ=[
['JFK','LHR','480000000368d00980001f8c0000f6084c0000000170f80f00000fc40001fc0a1c00000003707807000007f40009fc191c00000003c0180100000f9c33fcfc373c000007c380180000000fdc0247ec213c000007c380080000000ffc01fdfc6038000001e1000c0000000778060c004038000001c0000e0000000cd80ffc018038000003c0001e00000000300b04070068000007f00002000000003c1b0e08006800000ef003020000000002319e08007800000ef01ffe000000000231da0c0078000000d07fce000000000310b0040078000001ffc31f00000000062c781c0018000001fc035b000000003c38c8f00018000000000fff0000000060308f000010000000007fe70000000060330c00001000000004cfc0000000003024000000100e80001fc440000000001028000000300dc0003cc000000000001078000000200878007000000000000018d000000020303c00600000000000000ff000000020201e00e000000000000009c0000000',[[37.3,18],[43.9,16.3],[50.6,14.5],[57.3,12.8],[64,11],[70.7,9.2],[77.4,7.5],[84.1,5.7],[90.7,4]]],
['LAX','SYD','000000000000007df87800000000000000000000000001ffce7800000000000000000000000007e0060e0000000000000000000000000f8003040000000000000000000000018f00019e000000000000000000000003fc0000d7000000000000000000000003f000007fc00000000000000000000007d000603ec00000000000000000000005f3000007c00000000000000000000005b4000003200000000000000000000001f8500001300000000000000000000001fd204005300000000000000000000001ffc00001300000000000000000000000ffe40401000000000000000000000000bf3f10010000000000000000000000001fbf40018000000000000000000000003080020180000000000000000000000030500001000000000000000000000000174c00030000000000000000000000001fce000240000000000000000000000000c80006c000000000000000000000000008000f8000000000000000000000000010001e000000000000',[[71.4,4],[69.6,5.7],[67.8,7.4],[65.9,9.2],[64,11],[62.1,12.8],[60.2,14.6],[58.4,16.3],[56.6,18]]],
['JFK','LAX','000000e01008020042079e7c138000000000009c1008020041831e701f80000000000083f0080200408386f3de000000000001021e0802007fc6873c7c0000000000018201f003ffc07e86c07800000000000184011002004023ff407000000000000104021802006023104050000000000000840207fe0020421047f0000000000000c4020203c023c1107fe0000000000000e2020200403e41109de0000000000000c10202007ff0411999e0000000000000410402008018213f10e0000000000000408404008008312111e000000000000040840400800813e1e1e00000000000002067f40080080b013e70000000000000202c0ffc80080e1fc0f000000000000030180403fff80fe1806000060000000038180403f00ff80360e00000000000000c08040210081807fc800000000000000618080210081ff983800000000000000210080210081110c200000000000000039008021c08311066000000000000000170080203f821083c00000000',[[99,4],[90.3,5.7],[81.6,7.5],[72.8,9.2],[64,11],[55.2,12.8],[46.4,14.5],[37.7,16.3],[29,18]]],
['CDG','JNB','00000000000067fef81c00000000000000000000000067fde00e000000000000000000000000ff87c007000000000000000000000000f807c007000000000000000000000000f8073e03000000000000000000000000e06ffe03800000000000000000000000e00ff603c00000000000000000000000b039f69fe00000000000000000000000f030bfd7c00000000000000000000000f0e01977e0000000000000000000000390600f37f0000000000000000000000098200633f000000000000000000000008c3f0623e000000000000000000000008e033c01f0000000000000000000000082033921600000000000000000000000c2013e0060000000000000000000000042093e00c0000000000000000000000066013f01800000000000000000000000240194010000000000000000000000002c00e0010000000000000000000000003c0080038000000000000000000000001c0000008000000000000000000000001c001100000000000000',[[62.1,4],[62.5,5.7],[63,7.4],[63.5,9.2],[64,11],[64.5,12.8],[65,14.6],[65.5,16.3],[65.9,18]]],
['SFO','HND','c0001c001400000000f0000000008000800038007800000003c000000000400080006000e000000007000000000040008001e000800030001c000000000040000003b00000001000380000000000200000079fec000002838000000000001000000efe00000001be0000000000000800000e8000000000000000000000000c00e15a0000000000000000000000000780fff60000000000000000000000000180ed9c00000000000000000000000000e0f410000000000000000000000000003f7c20000000000000000000000000000e37c0000000000000000000000000000002c000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000000',[[120,9],[106.3,9.5],[92.4,10],[78.2,10.5],[64,11],[49.8,11.5],[35.6,12],[21.7,12.5],[8,13]]],
['MIA','GRU','000000000000101e00cef6200000000000000000000018040014032000000000000000000020181c800c01a00000000000000000002019f8001c01e0000000000000000000000d1c000800f000000000000000000000057e000800700000000000000000000007ff803800700000000000000000000001f0c01c0010000000000000000000000067c006001000000000000000000000003ec002f0100000000000000000008000087001f0a0000000000000000000000098180011e00000000000000000000000d01f0011e0000000000000000000000010018009c8000000000000000000000018018009c0000000000000000004080008010009c000000000000000000000000f010108e0000000000000000003100002020010e00000000000000000031000020e0012e0000000000000000002008002080011e0000000000000000003c00002500011c0000000000000000003000002700013c0000000000000000000000002e00027e000000000',[[59.6,4],[60.7,5.7],[61.8,7.5],[62.9,9.2],[64,11],[65.1,12.8],[66.2,14.5],[67.3,16.3],[68.4,18]]],
['LHR','SIN','000000000004007e1dc000000000000000000000000c0077f9e000000000000000000000000810cdf9e000000000000000000000001811fdc1f000000000000000000000001005ffc0f00000000000000000000000103ff800700000000000000000000000113f800078100000000000000000000011ff80007800000000000000000000001083f800f000000000000000000000001183ff00f02a000000000000000000001103fe007101000000000000000000003100ec003001000000000000000000002180480070070000000000000000000060c06e00da3d0000000000000000000040206f8cdc7c00000000000000000000003066df5ff40000000000000000000000303c53dfe40000000000000000000000303c73ffe00000000000000000000001119833ffe4000000000000000000000013f041fff00000000000000000000000114400f610000000000000000000000010e0404c30000000000000000000000012f00018200000000000',[[55.5,4],[57.6,5.7],[59.7,7.4],[61.8,9.2],[64,11],[66.2,12.8],[68.3,14.6],[70.4,16.3],[72.5,18]]],
['SEA','ANC','0000000000023c000000200c0de0000000000000100260000000387604800000000000001000e00000001fcf04800000000000000000f000000004070480000000000000040431e00000000004c000000000000006043bf00000000004c000000000000001001fdc000000000cc000000000000001e1ff0300000006fc80200000000000001ff6018000000ff8c000000000000000000001c000001fe8c000000000000000000001e000001ff8c000000000000000000000e000001bb8e000000000000000000000f0000001f0700000000000000000000078000001c03000000000000000000000780000008030000000000000000000001e0000000020000000000000000000000f000000002000070000000000000000078000000020000f0000000000000000038000000060001800000000000000000100000000200030000000000000000001000000003104e0000000000000000001000000005bf9c000000000000000000100000001f5ff80',[[71.7,18],[69.8,16.3],[67.9,14.5],[65.9,12.8],[64,11],[62.1,9.2],[60.1,7.5],[58.2,5.7],[56.3,4]]]
];
const TOWN={JFK:'NEW YORK',LHR:'LONDON',LAX:'LOS ANGELES',SYD:'SYDNEY',CDG:'PARIS',JNB:'JOHANNESBURG',SFO:'SAN FRANCISCO',HND:'TOKYO',MIA:'MIAMI',GRU:'SAO PAULO',SIN:'SINGAPORE',SEA:'SEATTLE',ANC:'ANCHORAGE'};
const ROUTEQ=[['JFK-LHR','BOS-MAD','IAD-CDG'],['SFO-SCL','LAX-SYD','LAX-HNL'],['BOS-SEA','ATL-SFO','JFK-LAX'],['CDG-JNB','LHR-CAI','MAD-LOS'],['SFO-SYD','SFO-HND','LAX-HNL'],['JFK-LIM','MIA-SCL','MIA-GRU'],['LHR-SIN','FRA-DEL','CDG-DXB'],['SFO-SEA','SEA-ANC','LAX-ANC']];
const bitsOf=h=>[...h].flatMap(c=>{const v=parseInt(c,16);return[v>>3&1,v>>2&1,v>>1&1,v&1]});

/* ---- reaction test ---- */
const PCOL=['#ffb020','#6db7ff','#3ee07f','#ff6fa0'];

F.push(
{id:'count',n:'Countdown',d:'Days until a trip, a birthday or a visit, with a tiny plane that gets closer each day. You set the date with the knob, so there’s no phone involved.',
 a:[['turn','Next countdown'],['hold','Add a new one: turn to the date, click, turn to the label, click']],demo:'+...+...+...h.+.+.+.+.+..c..+..+..c',
 make:()=>({i:0,h:0,e:0,L:[['NEW YEAR',new Date(new Date().getFullYear()+1,0,1),30],['VISIT',dayIn(12),30],['TRIP',dayIn(47),90],['BIRTHDAY',dayIn(0),30]]}),
 step(s,dt){if(s.h){s.h+=dt;if(s.h>.9){s.h=0;s.e=1;s.n=7;s.l=0}}},
 draw(s,t){if(s.e){const d=dayIn(s.n);text('5x7',s.e===1?'WHEN?':'WHAT IS IT?',0,0,C.a);text('5x7',s.e===1?'CLICK':'CLICK TO SAVE',128,0,C.d,'r');if(s.e===1){text('10x20',CAL[d.getMonth()]+' '+d.getDate(),0,6,C.w);text('5x7',['SUN','MON','TUE','WED','THU','FRI','SAT'][d.getDay()],128,13,C.b,'r')}else{text('10x20',LABELS[s.l],0,6,C.w);art(ICON[LABELS[s.l]][0],114,11,ICON[LABELS[s.l]][1])}text('5x7',s.e===1?s.n+' DAYS FROM NOW':CAL[d.getMonth()]+' '+d.getDate(),0,25,C.g);return}
  const[l,d,span,ic]=s.L[s.i],n=daysTo(d),I=ICON[ic||l]||ICON.TRIP;
  if(n<=0){for(let i=0;i<34;i++){const y=wrap(rnd(i)*40+t*(5+rnd(i+9)*7),38)-3;px(rnd(i+50)*128+Math.sin(t*2+i)*2,y,[C.a,C.g,C.b,'#ff6fa0'][i%4])}const w=width('6x13',l)+4;box(64-w/2,2,w,12);text('6x13',l,64,1,C.w,'c');box(43,16,42,10);text('5x7','IT’S TODAY'.replace('’',"'"),64,17,C.a,'c');return}
  text('5x7',l,0,0,C.a);text('5x7',CAL[d.getMonth()]+' '+d.getDate(),128,0,C.d,'r');let v=String(n),u='DAYS';if(n===1){const m=Math.max(0,Math.ceil((d-Date.now())/6e4));if(m<=1440){v=m>=60?Math.floor(m/60)+':'+String(m%60).padStart(2,'0'):String(m);u=m>=60?'HRS':'MIN'}}
  text('10x20',v,0,7,C.w);const w=width('10x20',v)+3;text('5x7',u,w,17,C.g);
  const x0=Math.max(62,w+24),x1=112,p=clamp(1-n/span,.04,.9),Y=q=>24-Math.sin(q*Math.PI)*10;for(let x=x0;x<x1;x++){const q=(x-x0)/(x1-x0);if(q<=p)px(x,Y(q),C.a);else if((x-x0)%3===0)px(x,Y(q),C.d)}const x=x0+(x1-x0)*p,y=Y(p)+Math.sin(t*2)*.6;box(x-4,y-3,9,6);mini(R(x),R(y),C.w);art(I[0],116,20,I[1]);
  s.L.forEach((_,i)=>box(i*4,29,2,2,i===s.i?C.a:C.l));if(s.h){box(0,22,128,10);text('5x7','HOLD TO ADD ONE',0,22,C.w);box(0,30,128*Math.min(1,s.h/.9),2,C.g)}},
 turn(s,d){if(s.e===1)s.n=clamp(s.n+d,1,365);else if(s.e===2)s.l=wrap(s.l+d,LABELS.length);else s.i=wrap(s.i+d,s.L.length)},
 click(s){if(s.e===1)s.e=2;else if(s.e===2){s.L.push([LABELS[s.l],dayIn(s.n),Math.max(30,s.n)]);s.i=s.L.length-1;s.e=0}},hold(s){if(!s.e)s.h=.01},release(s){s.h=0},back(s){if(s.e){s.e=0;return true}}},

{id:'alarm',n:'Sunrise alarm',d:'The display fills with dawn over the half hour before you need to be up. Press the button to snooze, or click the knob to stop it. It wakes you with light only, with no sound.',
 a:[['turn','Set the time'],['click','Alarm on or off. Stops it when it’s going']],extra:['Watch the sunrise',s=>{s.on=true;s.k=0;s.sn=0}],demo:'-.-...e......................m....c',
 make:()=>({m:420,on:true,k:null,sn:0,hi:0}),step(s,dt){s.hi-=dt;if(s.sn>0){s.sn-=dt;if(s.sn<=0)s.k=.55}if(s.k!=null&&!(s.sn>0))s.k=Math.min(1,s.k+dt/9)},
 draw(s,t){if(s.k==null){text('10x20',clock12(s.m),64,-1,s.on?C.w:C.d,'c');text('5x7',s.on?'SUNRISE STARTS '+clock12(s.m-30):'ALARM OFF',64,24,s.on?C.a:C.d,'c');const c=s.on?'#ffb020':'#3a4358';for(let a=0;a<=24;a++){const q=a/24*Math.PI;px(12+Math.cos(q)*6,18-Math.sin(q)*6,c)}for(const[x,y]of[[12,8],[3,10],[21,10]])px(x,y,c);box(3,18,19,1,c);return}
  if(s.sn>0){box(0,0,128,32,'#07060f');text('6x13','SNOOZING',64,4,'#a06a4a','c');text('5x7','BACK IN 9 MIN',64,20,'#6a4a40','c');return}
  const k=s.k,A=[[2,3,14],[44,26,96],[86,96,190],[70,150,235]],B=[[8,8,26],[214,74,52],[255,168,72],[255,226,150]],q=k*2.999,i=Math.floor(q),f=q-i;paintSky([mix(A[i],A[i+1],f),mix(B[i],B[i+1],f)]);starsOn(t,1-k*2.4);
  const y=36-k*24;for(let r=13;r>6;r--){g.globalAlpha=.1;disc(101,R(y),r,'#ffd070')}g.globalAlpha=1;disc(101,R(y),6,rgb(mix([255,110,50],[255,240,180],k)));for(let x=0;x<128;x++){const h=3+Math.sin(x*.05)*1.6+Math.sin(x*.13+2);box(x,32-h,1,h+1,rgb(mix([3,4,8],[26,74,40],k)))}
  shadow('10x20',clock12(s.m-30+30*k),2,-1,C.w);if(k>=1&&t%2.4<1.7)shadow('5x7','PRESS TO SNOOZE',2,20,C.w)},
 turn(s,d){if(s.k==null)s.m=wrap(s.m+d*5,1440)},click(s){if(s.k!=null){s.k=null;s.sn=0}else s.on=!s.on},back(s){if(s.k!=null&&!(s.sn>0)){s.sn=3;return true}}},

{id:'atc',n:'Air traffic control',d:'Planes circle until you clear them to land. Space them out so no two meet on the way in, and don’t leave one circling until it runs out of fuel.',
 a:[['turn','Choose a plane'],['click','Clear it to land']],demo:'c',auto:true,over:s=>s.st===2,
 make:()=>({st:0,p:[],n:0,i:0,w:0,sc:0,T:0}),
 step(s,dt){if(s.st!==1)return;s.T+=dt;s.w-=dt;if(s.w<=0&&s.p.length<6){inbound(s);s.w=Math.max(2.6,5-s.T*.025)}
  for(const p of s.p){if(!p.ok){p.a+=dt*p.v/(p.r?26:15);const[x,y]=orbit(p);p.h=Math.atan2(y-p.y,x-p.x);p.x=x;p.y=y;p.f-=dt/38;if(p.f<=0)return this.end(s,'OUT OF FUEL',p.n)}
   else{const to=p.ok===1?FIX:[126,16],v=p.v*(p.x>104?.75:1);p.h=Math.atan2(to[1]-p.y,to[0]-p.x);p.x+=Math.cos(p.h)*v*dt;p.y+=Math.sin(p.h)*v*dt;if(p.ok===1&&Math.hypot(p.x-FIX[0],p.y-FIX[1])<1)p.ok=2;if(p.x>=125){p.gone=true;s.sc++}}}
  const c=s.p.filter(p=>p.ok&&!p.gone);for(let i=0;i<c.length;i++)for(let j=i+1;j<c.length;j++)if(Math.hypot(c[i].x-c[j].x,c[i].y-c[j].y)<4.5)return this.end(s,'TOO CLOSE!',c[i].n+' AND '+c[j].n);
  const cur=s.p[s.i];s.p=s.p.filter(p=>!p.gone);s.i=Math.max(0,s.p.indexOf(cur));if(s.p[s.i]?.ok)this.turn(s,1);
  if(s.bot&&!c.some(p=>p.x<98)){const w=s.p.filter(p=>!p.ok).sort((a,b)=>a.f-b.f)[0];if(w){s.i=s.p.indexOf(w);w.ok=1}}},
 end(s,a,b){s.st=2;s.m=[a,b]},
 draw(s,t){if(s.st===2){text('6x13',s.m[0],64,-1,RED,'c');text('5x7',s.m[1],64,12,C.w,'c');text('5x7',s.sc+' LANDED',64,23,C.g,'c');return}
  for(const r of[0,1])for(let i=0;i<48;i++){const[x,y]=orbit({a:i/48*6.283,r});px(x,y,'#16233f')}for(let x=80;x<98;x+=3)px(x,16,Math.floor(t*10-x/3)%6?'#5a4510':C.a);box(98,14,30,5,'#2b3347');for(let x=101;x<127;x+=5)box(x,16,3,1,C.w);
  s.p.forEach((p,i)=>{const c=p.ok?C.g:p.f<.25?(t%.4<.2?RED:'#5a1a1a'):p.f<.5?C.a:C.b,a=Math.cos(p.h),b=Math.sin(p.h);px(p.x-a,p.y-b,c);px(p.x-a*2,p.y-b*2,c);px(p.x-b*1.4,p.y+a*1.4,c);px(p.x+b*1.4,p.y-a*1.4,c);px(p.x,p.y,c);px(p.x+a,p.y+b,C.w);if(i===s.i&&!p.ok)for(const[x,y]of[[-4,-4],[4,-4],[-4,4],[4,4]]){px(p.x+x,p.y+y,C.w);px(p.x+x-Math.sign(x),p.y+y,C.w);px(p.x+x,p.y+y-Math.sign(y),C.w)}});
  if(!s.st){box(4,9,82,14);text('6x13','CLICK TO PLAY',6,9,t%1.2<.8?C.w:C.d);return}
  text('5x7',s.sc+' DOWN',128,0,C.g,'r');const p=s.p[s.i];if(p&&!p.ok){text('5x7',p.n,128,22,C.w,'r');box(108,30,20,2,C.l);box(108,30,20*p.f,2,p.f<.25?RED:p.f<.5?C.a:C.g)}},
 turn(s,d){if(s.st!==1)return;for(let i=1;i<=s.p.length;i++){const j=wrap(s.i+d*i,s.p.length);if(!s.p[j].ok){s.i=j;return}}},
 click(s){if(s.st===1){const p=s.p[s.i];if(p&&!p.ok){p.ok=1;this.turn(s,1)}return}const b=s.bot;Object.assign(s,this.make(),{st:1,bot:b,w:3});inbound(s,.4);inbound(s,3.4)}},

{id:'route',n:'Guess the route',d:'A flight crosses the map and you pick its two airports. The maps are the same ones the live display draws.',
 a:[['turn','Choose an answer'],['click','Lock it in']],demo:'...c....+..c....+.+..c',
 make:()=>({q:0,o:0,res:null,k:0,streak:0,im:{}}),step(s,dt){if(s.res!=null&&(s.k+=dt)>2.4){s.res=null;s.k=0;s.q=(s.q+1)%MAPQ.length;s.o=0;s.t0=null}},
 draw(s,t){const m=MAPQ[s.q],b=s.im[s.q]=s.im[s.q]||bitsOf(m[2]),P=m[3],at=p=>{const i=Math.min(7.999,p*8),k=Math.floor(i),f=i-k;return[0,1].map(j=>P[k][j]*(1-f)+P[k+1][j]*f)};s.t0??=t;
  g.fillStyle='#33507a';for(let i=0;i<2944;i++)if(b[i])g.fillRect(i%128,i>>7,1,1);const p=((t-s.t0)*.22)%1.25;for(let i=0;i<=60;i++){const[x,y]=at(i/60);if(i/60<=p)px(x,y,C.a);else if(i%3===0)px(x,y,'#8a93a8')}for(const e of[P[0],P[8]]){px(e[0],e[1],C.w);for(const[x,y]of[[1,0],[-1,0],[0,1],[0,-1]])px(e[0]+x,e[1]+y,C.a)}const[x,y]=at(Math.min(1,p));mini(R(x),R(y),C.w);
  box(0,23,128,9);const ans=m[0]+'-'+m[1];if(s.res!=null){const n=TOWN[m[0]]+' - '+TOWN[m[1]];text('5x7',width('5x7',n)>126?ans:n,64,24,s.res?C.g:RED,'c')}else{let X=2;ROUTEQ[s.q].forEach((o,i)=>{X=pick(o,X,24,i===s.o)+3})}
  if(s.streak>1){const v='STREAK '+s.streak;box(127-width('5x7',v),0,42,8);text('5x7',v,128,0,C.g,'r')}},
 turn(s,d){if(s.res==null)s.o=wrap(s.o+d,3)},click(s){if(s.res!=null)return;s.res=ROUTEQ[s.q][s.o]===MAPQ[s.q][0]+'-'+MAPQ[s.q][1];s.k=0;s.streak=s.res?s.streak+1:0}},

{id:'react',n:'Reaction test',d:'Wait for the runway lights to turn green, then click as fast as you can. Up to four people take turns, and the display names the winner.',
 a:[['turn','How many are playing'],['click','Start, take off, next player']],demo:'+..c',auto:true,over:s=>s.st===4,
 make:()=>({st:0,n:1,p:0,k:0,r:[]}),
 step(s,dt){s.k+=dt;if(s.st===1&&s.k>s.w){s.st=2;s.k=0;s.at=performance.now();s.bw=.2+Math.random()*.15}else if(s.bot){if(s.st===2&&s.k>s.bw)this.click(s);else if(s.st===3&&s.k>1.8)this.click(s)}},
 draw(s,t){const c=PCOL[s.p];if(s.st===4){const o=s.r.map((v,i)=>[v,i]).sort((a,b)=>a[0]-b[0]);text('6x13',s.n>1?'PLAYER '+(o[0][1]+1)+' WINS':o[0][0]<9999?o[0][0]+' MS':'TOO SOON',64,-1,PCOL[o[0][1]],'c');if(s.n>1)o.slice(0,4).forEach(([v,i],k)=>{const x=k%2?68:4,y=13+(k>>1)*10;text('5x7','P'+(i+1),x,y,PCOL[i]);text('5x7',v<9999?v+' MS':'EARLY',x+15,y,C.w)});else text('5x7',o[0][0]<220?'QUICK HANDS!':o[0][0]<320?'CLEAN TAKEOFF':'STILL BOARDING?',64,16,C.w,'c');return}
  if(!s.st){text('6x13',s.n===1?'1 PLAYER':s.n+' PLAYERS',64,-1,C.w,'c');for(let i=0;i<4;i++){const x=43+i*14;disc(x,16,3,i<s.n?PCOL[i]:'#232b3d')}text('5x7','CLICK TO START',64,24,t%1.2<.8?C.a:C.d,'c');return}
  box(0,26,128,6,'#1d2332');for(let x=2;x<128;x+=8)box(x,29,4,1,'#8f9ab5');const go=s.st===2,on=s.st===1?Math.min(5,Math.floor(s.k/.45)):0;
  if(s.st===3){const v=s.r[s.p];text('10x20',v<9999?v+' MS':'TOO SOON',64,-1,v<9999?C.w:RED,'c');const x=10+s.k*s.k*70;if(v<9999&&x<140)mini(R(x),R(25-Math.max(0,s.k-.4)*14),c);else if(v>=9999)mini(10,25,c);return}
  for(let i=0;i<5;i++)disc(32+i*16,12,5,go?C.g:i<on?'#ff3b30':'#1c2233');mini(10,25,c);if(s.n>1)text('5x7','P'+(s.p+1),0,0,c);if(go)text('5x7','GO!',128,0,C.g,'r')},
 turn(s,d){if(!s.st)s.n=clamp(s.n+d,1,4)},
 click(s){if(s.st===0||s.st===4){if(s.st===4){const n=s.n,b=s.bot;Object.assign(s,this.make(),{n,bot:b})}this.arm(s)}else if(s.st===1){s.r[s.p]=9999;s.st=3;s.k=0}else if(s.st===2){s.r[s.p]=R(performance.now()-s.at);s.st=3;s.k=0}else if(s.p<s.n-1){s.p++;this.arm(s)}else{s.st=4;s.k=0}},
 arm(s){s.st=1;s.k=0;s.w=2.9+Math.random()*2.6}},

{id:'window',n:'Window seat',d:'The view past the wing, with the sun or moon roughly where it is right now. On the real display, the weather outside sets the clouds.',
 a:[['turn','Look ahead through the day'],['click','Back to now']],extra:['Change the weather',s=>s.w=(s.w+1)%3],demo:'+.+.+.+.+.+.+.+.+.+.+.+..e....e....e..c',
 make:()=>({o:0,v:0,w:0,hi:0}),step(s,dt){s.v+=(s.o-s.v)*Math.min(1,dt*3);s.hi-=dt},
 draw(s,t){const m=wrap((s.fix??nowMin())+s.v*30,1440),k=skyAt(m),day=clamp(Math.min(m-330,1170-m)/90,0,1),st=s.w===2;if(st)k.forEach((c,i)=>k[i]=mix(c,[40,44,60].map(v=>v*(.35+day)),.7));paintSky(k,26);if(!st)starsOn(t,1-day*1.6,14);
  if(m>350&&m<1140){const q=(m-350)/790,x=8+q*88,y=19-Math.sin(q*Math.PI)*14;if(!st){for(let r=8;r>4;r--){g.globalAlpha=.13;disc(R(x),R(y),r,'#ffe0a0')}g.globalAlpha=1;disc(R(x),R(y),3,'#fff2c8')}}else if(!st){const q=wrap(m-1140,1440)/650,x=8+q*88,y=17-Math.sin(q*Math.PI)*12;for(let a=-3;a<=3;a++)for(let b=-3;b<=3;b++)if(a*a+b*b<12&&(a-2)**2+(b+1)**2>6)px(R(x)+a,R(y)+b,'#e6ecff')}
  const ground=mix([5,8,18],[38,92,84],day);box(0,22,128,10,rgb(ground));if(s.w===0){for(let i=0;i<26;i++){const x=wrap(rnd(i+7)*150-t*3.2,150)-10,y=23+rnd(i+77)*8;if(day<.35)px(x,y,i%4?'#ffc35c':'#fff');else box(x,y,4+rnd(i)*6,1,rgb(mix(ground,[96,150,84],rnd(i+2)*.6)))}}
  else{const c=mix(st?[24,27,40]:[34,38,62],st?[104,110,128]:[238,242,250],day),lo=mix(c,k[1],.35),fl=st&&rnd(Math.floor(t*6))>.93;for(let l=0;l<3;l++)for(let x=0;x<128;x++){const u=x+t*(2+l*2.4),h=3+Math.sin(u*.09+l*2)*1.6+Math.sin(u*.23+l)*1.1,y=20+l*3.4-h*.6;box(x,y,1,32-y,rgb(fl&&Math.abs(x-rnd(Math.floor(t))*128)<20?[225,230,255]:mix(mix(c,lo,1-l*.4),[0,0,0],l*.07)))}}
  if(st)for(let i=0;i<12;i++){const x=wrap(rnd(i)*128+t*46,140)-6,y=rnd(i+8)*22;g.globalAlpha=.5;box(x,y,4,1,'#b8c8ee');g.globalAlpha=1}
  poly([[128,24],[128,31],[92,22],[88,18],[90,18]],0,0,rgb(mix([28,32,46],[196,204,218],day)));poly([[128,28],[128,32],[98,24.5]],0,0,rgb(mix([18,20,30],[140,150,170],day)));poly([[88,18],[91,18],[89,12],[87,12]],0,0,rgb(mix([40,44,60],[255,90,77],.2+day*.8)));px(87,12,t%1.4<.12?'#fff':RED);
  for(let y=0;y<32;y++)for(let x=0;x<9;x++){const Y=Math.max(0,9-Math.min(y,31-y));if((9-x)**2+Y*Y>81){px(x,y,'#000');px(127-x,y,'#000')}}
  if(s.hi>0)shadow('5x7',Math.round(s.o)?clock12(m):'NOW',9,3,C.w)},
 turn(s,d){s.o=clamp(s.o+d,-48,48);s.hi=1.5},click(s){s.o=0;s.hi=1.5}},

{id:'fire',n:'Fireworks',d:'Each click sends one up. Leave it alone and it puts on a slow show by itself.',
 a:[['turn','Change the color'],['click','Launch one']],demo:'c..c..+.c.+.c.+.c.c.+.c.c.c',
 make:()=>({c:0,fx:[],w:.3,hi:0}),step(s,dt){s.hi-=dt;s.w-=dt;if(s.w<=0){shell(s);s.w=1.6+Math.random()*2}for(const f of s.fx){f.k+=dt;if(f.up){f.y-=dt*30;if(f.y<=f.to){f.up=false;f.k=0}}}s.fx=s.fx.filter(f=>f.up||f.k<2.1)},
 draw(s,t){for(let y=0;y<32;y++)box(0,y,128,1,rgb([2+y*.35,2+y*.3,10+y*.9]));for(const f of s.fx){if(f.up){px(f.x,f.y,'#fff');px(f.x,f.y+1,'#ffc84a');px(f.x,f.y+3,'#7a4a1a');continue}
   if(f.k<.1){disc(R(f.x),R(f.y),3,'#fff');continue}const e=1-Math.exp(-f.k*3.2),n=f.kind===2?18:26;for(let i=0;i<n;i++){const a=i/n*6.283+f.r,v=f.kind===0?(i%2?13:7.5):f.kind===1?5+rnd(i+Math.floor(f.r*20))*10:14,fall=(f.kind===2?6:3)*f.k*f.k;for(let q=0;q<(f.kind===2?5:3);q++){const h=Math.max(0,e-q*.07);g.globalAlpha=clamp((1-f.k/2.1)**.6*(1-q*.22)*(f.k>1.1&&rnd(i+Math.floor(t*14))>.6?.25:1),0,1);px(f.x+Math.cos(a)*v*h,f.y+Math.sin(a)*v*h*.8+fall*(1-q*.12),q===0&&f.k<.5?'#fff':f.kind===1&&i%2?mixHex(f.c):f.c)}}g.globalAlpha=1}
  for(let b=0,X=0;X<128;b++){const w=5+R(rnd(b+31)*9),h=2+R(rnd(b+90)*4);box(X,32-h,w,h,'#05060c');if(rnd(b)>.5)px(X+2,31,'#6a4a1a');X+=w}
  if(s.hi>0){shadow('5x7',SPARK[s.c][0],1,1,SPARK[s.c][1]||C.w)}},
 turn(s,d){s.c=wrap(s.c+d,SPARK.length);s.hi=1.3},click(s){shell(s);s.w=4}}
);
function mixHex(h){return rgb(mix([1,3,5].map(i=>parseInt(h.slice(i,i+2),16)),[255,255,255],.55))}

// Where they sit in the menu. The last entry is a shorter label for the display.
MENU[1].items.push(['Countdown','count'],['Sunrise alarm','alarm']);
MENU[2].items.push(['Air traffic control','atc',undefined,'Air control'],['Guess the route','route',undefined,'Guess route'],['Reaction test','react']);
MENU[3].items.push(['Window seat','window'],['Fireworks','fire'],['Northern lights','scenes',3,'Aurora'],['City at night','scenes',4],['Rainy window','scenes',5]);
