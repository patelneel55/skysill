// Fourth round, for avgeeks: the cockpit view, what the controllers say, where
// the plane has been today, and a hall of fame.

/* ---- cockpit view ---- */
// A whole flight in 40 seconds: knots, feet, pitch, bank and heading at k from 0 to 1
function instruments(k){k=wrap(k,1);const up=clamp(k/.3,0,1),dn=clamp((k-.66)/.34,0,1),s=x=>x*x*(3-2*x),alt=36000*s(up)*(1-s(dn)),climb=k<.3?Math.sin(up*Math.PI):k>.66?-Math.sin(dn*Math.PI):0;
 return{alt:Math.max(0,alt),kt:k<.3?145+325*s(Math.min(1,up*1.15)):k>.66?470-330*s(dn):470,pitch:2+climb*(climb>0?10:4.5),bank:22*Math.sin(k*19)*Math.exp(-((wrap(k,.33)-.17)**2)*130),hdg:68+34*Math.sin(k*7),climb}}
const INS=instruments;
function cockpit(f){const X0=27,X1=93,cx=60,cy=12,th=Math.tan(f.bank*D2R);
 for(let x=X0;x<=X1;x++){const h=cy+f.pitch*.85+(x-cx)*th;for(let y=0;y<25;y++)px(x,y,y<h-.5?rgb(mix([26,92,190],[74,150,232],clamp(y/Math.max(1,h),0,1))):y<h+.5?'#ffffff':rgb(mix([134,84,38],[78,46,20],clamp((y-h)/14,0,1))))}
 for(const p of[-10,-5,5,10,15,20]){const o=cy+(f.pitch-p)*.85,w=p%10?3:6;if(o<1||o>23)continue;for(let q=-w;q<=w;q++){const y=o+q*th;if(y>=0&&y<24)px(cx+q,y,'#dfe8f6')}}
 for(const s of[-1,1]){box(cx+(s<0?-14:8),cy,7,1,'#000');box(cx+(s<0?-14:8),cy-1,7,1,C.a);px(cx+s*8,cy,C.a)}box(cx-1,cy-1,2,2,C.a);
 // heading, along the bottom
 box(X0,25,67,7,'#0c0f18');for(let d=-40;d<=40;d+=5){const h=R(f.hdg/5)*5+d,x=cx+(h-f.hdg)*1.1;if(x<X0+1||x>X1-1)continue;const n=wrap(h,360);if(n%30===0){const s=n%90?String(n/10).padStart(2,'0'):'NESW'[n/90],w=width('5x7',s);if(x-w/2>X0&&x+w/2<X1+1)text('5x7',s,R(x-w/2)+1,26,n%90?'#cfd8ea':C.a)}else if(n%10===0)px(x,31,'#56607c')}px(cx,25,C.a);px(cx-1,24,C.a);px(cx,24,C.a);px(cx+1,24,C.a);
 // speed on the left, height on the right
 const tape=(x,w,v,step,gap,left,fmt,now)=>{box(x,0,w,32,'#10141f');const b=Math.floor(v/step);for(let n=b-2;n<=b+3;n++){if(n<0)continue;const y=R(15.5-(n*step-v)/step*gap);if(y<-4||y>36||Math.abs(y-15.5)<9)continue;box(left?x+w-3:x,y,3,1,'#7f8cb0');const s=fmt(n*step);text('5x7',s,left?x+w-4:x+w,y-3,'#8f9ab8','r')}box(x,11,w,10,C.a);box(x+1,12,w-2,8,'#000');text('5x7',now,x+w-1,13,C.w,'r')};
 tape(0,26,f.kt,20,11,true,n=>String(n),String(R(f.kt)));tape(95,33,f.alt,1000,11,false,n=>n>=1000?R(n/1000)+'000':'0',comma(R(f.alt/20)*20));
 if(Math.abs(f.climb)>.12){const u=f.climb>0;for(let i=0;i<3;i++)box(99-i,(u?7+i:24-i),1+i*2,1,C.g)}}
const COCK=[['UA2834','LEAH',0],['AS386','MAYA',.35],['BA117','ARJUN',.71]];

/* ---- on the radio ---- */
const SAID={BA:'SPEEDBIRD',YX:'BRICKYARD','5Y':'GIANT',EI:'SHAMROCK',CI:'DYNASTY',UA:'UNITED',B6:'JETBLUE',DL:'DELTA',LH:'LUFTHANSA',FX:'FEDEX',AS:'ALASKA'};
const ONES='ZERO ONE TWO THREE FOUR FIVE SIX SEVEN EIGHT NINE TEN ELEVEN TWELVE THIRTEEN FOURTEEN FIFTEEN SIXTEEN SEVENTEEN EIGHTEEN NINETEEN'.split(' '),TENS='  TWENTY THIRTY FORTY FIFTY SIXTY SEVENTY EIGHTY NINETY'.split(' ');
// American controllers read numbers in pairs: 2834 is twenty-eight thirty-four
const pair=s=>{const n=+s;return s.length===1?ONES[n]:n<10?(n?'ZERO '+ONES[n]:'HUNDRED'):n<20?ONES[n]:TENS[Math.floor(n/10)]+(n%10?'-'+ONES[n%10]:'')};
const spoken=s=>s.length<3?pair(s):s.length===3?ONES[+s[0]]+' '+pair(s.slice(1)):pair(s.slice(0,2))+' '+pair(s.slice(2));
const ONAIR=[['BA','117','777-200',1,'LHR','JFK',6200,4.1,70],['YX','4512','E175',0,'DCA','LGA',3900,6.8,205],['5Y','8102','747-8F',1,'ANC','JFK',9400,8.2,320],['EI','105','A330',1,'DUB','JFK',7100,5.5,40],['CI','12','A350',1,'TPE','JFK',11800,9,350],['UA','2834','737 MAX 9',0,'PHX','EWR',8300,7.4,260]];

/* ---- where this plane has been today ---- */
// Each leg: from, to, took off, landed (minutes of the day), minutes late. The last one may still be flying.
const DAYS=[{t:'N47434',k:'737 MAX 9',w:'LEAH',me:2,L:[['DEN','SFO',372,531,0],['SFO','PHX',603,718,8],['PHX','EWR',783,1018,-20]],at:2.6,mi:[967,651,2133]},
{t:'N301DV',k:'A321',w:'DL1187',me:2,L:[['MCO','ATL',365,448,0],['ATL','MSP',512,668,14],['MSP','LGA',745,905,6],['LGA','ATL',985,1135,0]],at:2.45,mi:[404,907,1020,762]},
{t:'N263AK',k:'737-900',w:'MAYA',me:3,L:[['ANC','SEA',342,546,0],['SEA','SAN',588,740,18],['SAN','SEA',795,965,32],['SEA','BOS',1010,1323,25]],at:2.55,mi:[1448,1050,1050,2496]}];
function planeDay(D,sel,t){const n=D.L.length,X=i=>8+i*112/n,cur=Math.floor(D.at);text('5x7',D.t,0,0,C.w);
 const mi=D.mi.reduce((a,m,i)=>a+(i<cur?m:i===cur?m*(D.at-cur):0),0);text('5x7',comma(mi)+' MI TODAY',128,0,C.d,'r');
 for(let i=0;i<n;i++){const a=X(i),b=X(i+1),on=i===sel;for(let x=a+3;x<b-2;x++){const k=(x-a)/(b-a),done=i+k<D.at;if(done)px(x,20,on?C.a:'#a8741a');else if((x-R(a))%3===0)px(x,20,on?'#aeb6c8':'#4a546e')}}
 for(let i=0;i<=n;i++){const x=X(i),code=i?D.L[i-1][1]:D.L[0][0],hit=i===sel||i===sel+1;disc(R(x),20,1,i<=D.at?(hit?C.a:'#a8741a'):(hit?C.w:'#4a546e'));text('5x7',code,clamp(R(x)-7,0,113),11,hit?C.w:'#6b7690')}
 const x=X(D.at);box(R(x)-4,18,9,5);mini(R(x),20,C.w);
 const[a,b,o,l,late]=D.L[sel],st=sel<cur?'LANDED '+clock12(l):sel===cur?(sel<D.me?'NOW FLYING TO '+b:'IN THE AIR NOW'):'LEAVES '+clock12(o),mine=sel===D.me;
 const v=late>0?late+' LATE':late<0?-late+' EARLY':'ON TIME';text('5x7',mine&&t%4>2.4?D.w+(/\d/.test(D.w)?'':"'S FLIGHT"):st,0,25,mine?C.a:C.b);text('5x7',v,128,25,late>10?C.a:C.g,'r')}

/* ---- hall of fame ---- */
const sh=(f,c)=>pts=>poly(pts,f[0],f[1],c);
const LEGENDS=[
['CONCORDE','1969',['NEW YORK-LONDON: 2H 53M','TWICE THE SPEED OF SOUND','GREW 6+ INCHES IN FLIGHT'],(x,y)=>{const a=sh([x,y],'#eef2fa'),b=sh([x,y],'#b9c4da');b([[12,0],[30,-3],[44,-1],[44,1],[30,3],[12,0]]);b([[4,-10],[12,-10],[24,-4],[44,-1.5],[44,1.5],[24,4],[12,10],[4,10],[7,0]]);a([[0,-1],[46,-1],[58,0],[46,1],[0,1]]);a([[0,-1.2],[46,-1.2],[59,.3],[46,1.6],[0,1.6]]);box(x+6,y-6,6,2,'#6b7690');box(x+6,y+5,6,2,'#6b7690');box(x+2,y,9,1,'#3f6fd0')}],
['BOEING 747','1969',['QUEEN OF THE SKIES','SIX MILLION PARTS','FLYING FOR OVER 50 YEARS'],(x,y)=>{const a=sh([x,y],'#eef2fa');sh([x,y],'#3f6fd0')([[1,-12],[7,-12],[14,-3],[4,-3]]);a([[0,-3],[36,-3],[40,-7],[52,-7],[57,-3],[60,0],[57,3],[50,4],[12,4]]);box(x+4,y,53,1,'#3f6fd0');for(let i=14;i<50;i+=2)px(x+i,y-2,'#33415c');for(let i=42;i<52;i+=2)px(x+i,y-5,'#33415c');px(x+54,y-5,'#33415c');sh([x,y],'#aab5c9')([[30,2],[38,2],[22,9],[16,9]]);box(x+32,y+5,7,3,'#7f8aa3');box(x+24,y+7,6,3,'#7f8aa3')}],
['SR-71','1964',['LA TO DC IN 64 MINUTES','NONE WAS EVER SHOT DOWN','ABOVE 85,000 FEET'],(x,y)=>{const a=sh([x,y],'#56617c'),b=sh([x,y],'#3d465e');b([[6,-10],[16,-10],[30,-2],[30,2],[16,10],[6,10],[8,0]]);a([[2,-1.5],[30,-3],[50,-2],[60,0],[50,2],[30,3],[2,1.5]]);for(const s of[-7,6]){box(x+6,y+s,20,2,'#6d7994');px(x+26,y+s,'#9aa6bd');box(x-1,y+s,7,2,C.a);box(x-4,y+s,3,2,'#ff7a3a')}box(x+46,y,4,1,'#8fb4ff')}],
['DC-3','1935',['STILL FLYING 90 YEARS ON','MADE AIRLINES PROFITABLE','OVER 10,000 WERE BUILT'],(x,y,t)=>{const a=sh([x,y],'#cdd6e6');a([[4,-9],[9,-10],[14,-2],[6,-1]]);a([[2,0],[14,-4],[40,-7],[48,-6],[54,-2],[53,2],[44,4],[20,3]]);for(let i=20;i<42;i+=4)box(x+i,y-4,2,2,'#33415c');box(x+46,y-5,3,2,'#33415c');sh([x,y],'#97a3bb')([[26,1],[42,1],[40,4],[28,4]]);box(x+38,y-1,8,4,'#7f8aa3');const q=Math.floor(t*16)%2;box(x+46,y-(q?5:1),1,q?12:5,'#ffcf6b');box(x+39,y+4,3,4,'#5b657b');px(x+5,y+2,'#5b657b')}],
['WRIGHT FLYER','1903',['FIRST FLIGHT: 12 SECONDS','IT WENT 120 FEET','THE PILOT LAY DOWN'],(x,y,t)=>{box(x+4,y-8,46,2,'#e8d6ac');box(x+4,y+3,46,2,'#e8d6ac');for(let i=7;i<50;i+=7)box(x+i,y-6,1,9,'#a98550');for(let i=0;i<3;i++)line(x+7+i*14,y+2,x+14+i*14,y-6,'#5b4a2c');const q=Math.floor(t*12)%2;for(const e of[14,39])box(x+e,y-(q?6:2),1,q?9:3,C.a);box(x+22,y+1,9,2,'#33415c');px(x+31,y,'#f2c9a0');box(x+12,y+7,30,1,'#a98550')}],
['SPIRIT OF ST LOUIS','1927',['NEW YORK TO PARIS, ALONE','33 AND A HALF HOURS','NO WINDOW AT THE FRONT'],(x,y,t)=>{const a=sh([x,y],'#b8c2d4');a([[4,-8],[9,-8],[14,-1],[4,0]]);a([[4,-1],[22,-4],[44,-5],[50,-2],[50,3],[40,5],[22,4]]);box(x+24,y-8,20,2,'#dfe6f2');line(x+30,y+3,x+27,y-6,'#7f8aa3');line(x+38,y+4,x+41,y-6,'#7f8aa3');box(x+30,y-3,4,3,'#33415c');disc(x+49,y,2,'#8a7a5a');const q=Math.floor(t*16)%2;box(x+52,y-(q?7:1),1,q?14:3,'#ffcf6b');disc(x+38,y+9,2,'#5b657b');line(x+38,y+5,x+38,y+8,'#7f8aa3')}],
['AIRBUS A380','2005',['ROOM FOR 853 PEOPLE','TWO FULL DECKS','HALF THE NOISE OF A 747'],(x,y)=>{const a=sh([x,y],'#eef2fa');sh([x,y],'#ff5a4d')([[1,-13],[7,-13],[15,-4],[4,-4]]);a([[0,-2],[10,-6],[46,-7],[54,-5],[59,0],[56,4],[48,5],[12,5]]);for(let i=14;i<52;i+=2){px(x+i,y-4,'#33415c');px(x+i,y,'#33415c')}box(x+54,y-2,2,1,'#33415c');sh([x,y],'#aab5c9')([[28,3],[38,3],[20,9],[14,9]]);box(x+31,y+6,7,3,'#7f8aa3');box(x+22,y+8,6,3,'#7f8aa3')}],
['ANTONOV AN-225','1988',['SIX ENGINES, 32 WHEELS','ONLY ONE EVER FLEW','CARRIED THE BURAN SHUTTLE'],(x,y)=>{const a=sh([x,y],'#eef2fa');a([[0,-2],[12,-5],[48,-6],[56,-3],[60,0],[56,4],[10,4]]);box(x+2,y-3,10,2,'#c4cee0');sh([x,y],'#c4cee0')([[0,-12],[7,-12],[9,-2],[2,-2]]);box(x+6,y-1,50,1,'#ffc917');box(x+6,y,50,1,'#3f78e0');sh([x,y],'#aab5c9')([[28,-6],[42,-6],[26,-2],[18,-2]]);for(const e of[20,27,34])box(x+e,y-1,5,3,'#7f8aa3');box(x+54,y-3,2,1,'#33415c');for(let i=24;i<40;i+=2)px(x+i,y+5,'#5b657b')}]];

F.push(
{id:'cockpit',nu:4,n:'Cockpit view',d:'What the pilots see: speed on the left in knots, height on the right in feet, heading at the bottom, and the horizon in the middle. It’s one more screen in the Live flights cycle. This mock squeezes a flight into 40 seconds.',a:[['turn','The next flight. In Live flights, it moves to the next screen']],demo:'..........+......+......+',
 make:()=>({i:0,k:.09}),step(s,dt){s.k+=dt/40},
 draw(s,t){const c=COCK[s.i];cockpit(INS(s.k+c[2]));if(s.hi>t){box(27,0,67,9);text('5x7',c[1]+' '+c[0],60,1,C.a,'c')}},turn(s,d,t){s.i=wrap(s.i+d,3);s.hi=t+1.4}},

{id:'radio',nu:4,n:'Radio callsigns',d:'What controllers call each plane. British Airways is “Speedbird”, and big jets add “heavy”. Click to compare a full screen with a line on the radar.',a:[['turn','Next plane'],['click','Full screen, or on the radar']],demo:'.......+.......+.......+...c.......+.......+......c',
 make:()=>({i:0,k:0,r:false}),step(s,dt){s.k+=dt},
 draw(s,t){const a=ONAIR[s.i],say=SAID[a[0]],num=spoken(a[1])+(a[3]?' HEAVY':''),W=num.split(' '),n=Math.floor((s.k-.9)/.38),talk=s.k>.35&&n<W.length+1;
  if(s.r){const L=ONAIR.map(o=>[0,0,0,0,0,o[7],o[8]]);radar(t,10,s.i,L);text('6x13',a[0]+a[1],36,-2,C.w);text('5x7',a[2].replace(' MAX 9',''),128,1,C.b,'r');const alt=s.k%6>3;text('5x7',a[4]+'-'+a[5],36,13,C.w);text('5x7',R(a[7])+'MI '+dirOf(a[8]),128,13,C.g,'r');const q='"'+say+' '+a[1]+(a[3]?' HEAVY':'')+'"';if(alt||width('5x7',q)>92&&alt)text('5x7',comma(a[6])+' FT',36,24,C.a);else text('5x7',width('5x7',q)>92?'"'+say+' '+a[1]+'"':q,36,24,C.a);return}
  text('5x7',a[0]+a[1],0,0,C.b);text('5x7',a[2],128,0,C.d,'r');if(s.k>.35)text('6x13',say,0,9,C.w);for(let i=0;i<20;i++){const e=Math.sin((i+.5)/20*Math.PI),h=talk?1+R(Math.abs(Math.sin(t*17+i*1.9)*Math.sin(t*7.3+i*.7))*5*e):0;box(69+i*3,15-h,2,h*2+1,talk?C.g:'#1f5a3c')}
  text('5x7',W.slice(0,Math.max(0,n+1)).join(' '),0,25,C.a)},
 turn(s,d){s.i=wrap(s.i+d,ONAIR.length);s.k=0},click(s){s.r=!s.r;s.k=0}},

{id:'day',nu:4,n:'This plane’s day',d:'Everywhere this exact plane has flown today, with what’s next. If your person’s plane is still on its way in, you’ll see that too. These days are samples.',a:[['turn','Look at each flight'],['click','Another plane']],demo:'...-...-....c....-...+.....c....+....-...-',
 make:()=>({p:0,i:2,k:0}),step(s,dt){s.k+=dt},
 draw(s,t){planeDay(DAYS[s.p],s.i,t)},turn(s,d){s.i=clamp(s.i+d,0,DAYS[s.p].L.length-1)},click(s){s.p=wrap(s.p+1,DAYS.length);s.i=Math.floor(DAYS[s.p].at)}},

{id:'fame',nu:4,n:'Hall of fame',d:'The legends, each with a drawing and a few facts.',a:[['turn','Next aircraft'],['click','Another fact']],demo:'...c...c...+....+....+....+....+....+....+',
 make:()=>({i:0,f:0,k:0}),step(s,dt){s.k+=dt},
 draw(s,t){const[n,y,f,d]=LEGENDS[s.i],e=1-Math.min(1,s.k*2.2),x=R(-e*e*70)+2;for(let i=0;i<5;i++)box(wrap(i*29-t*(9+i*3),90)-14,4+i*4,6,1,'#1b2438');d(x+1,13+R(Math.sin(t*1.3)*.7),t);box(67,0,61,24);
  const w=n.length>10?n.split(' '):[n];if(n.length>10){const k=n==='SPIRIT OF ST LOUIS'?['SPIRIT OF','ST LOUIS']:w;text('5x7',k[0],128,1,C.w,'r');text('5x7',k.slice(1).join(' '),128,9,C.w,'r');text('5x7',y,128,17,C.b,'r')}else{text('6x13',n,128,-1,C.w,'r');text('5x7',y,128,13,C.b,'r')}
  box(0,24,128,8);text('5x7',f[s.f],0,25,C.a)},
 turn(s,d){s.i=wrap(s.i+d,LEGENDS.length);s.f=0;s.k=0},click(s){s.f=(s.f+1)%3}}
);
MENU[0].items.push(['Hall of fame','fame']);
// Shown on this page under Flights, but on the display they live inside Live flights
const INSIDE=[['Cockpit view','cockpit'],['Radio callsigns','radio'],['This plane’s day','day']];
