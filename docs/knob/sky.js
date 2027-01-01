// The real sky over New York: where the moon, the planets and the stars are,
// worked out from the date. The planets are right to half a degree, the moon to one.
const HOMELAT=40.71,HOMELON=-74.01,D2R=Math.PI/180,sind=a=>Math.sin(a*D2R),cosd=a=>Math.cos(a*D2R),norm=a=>((a%360)+360)%360;
const dayNo=ms=>ms/864e5-10957.5; // days since noon on 1 January 2000
// a, e, inclination, mean longitude, longitude of perihelion, ascending node, then the change per century of the last four
const ORBIT={MERCURY:[.38709927,.20563593,7.00497902,252.2503235,77.45779628,48.33076593,149472.67411175,.16047689,-.12534081],VENUS:[.72333566,.00677672,3.39467605,181.9790995,131.60246718,76.67984255,58517.81538729,.00268329,-.27769418],EARTH:[1.00000261,.01671123,0,100.46457166,102.93768193,0,35999.37244981,.32327364,0],MARS:[1.52371034,.0933941,1.84969142,-4.55343205,-23.94362959,49.55953891,19140.30268499,.44441088,-.29257343],JUPITER:[5.202887,.04838624,1.30439695,34.39644051,14.72847983,100.47390909,3034.74612775,.21252668,.20469106],SATURN:[9.53667594,.05386179,2.48599187,49.95424423,92.59887831,113.66242448,1222.49362201,-.41897216,-.28867794]};
function around(name,d){const[a,e,i,L0,w0,O0,Ld,wd,Od]=ORBIT[name],c=d/36525,w=w0+wd*c,O=O0+Od*c,M=norm(L0+Ld*c-w);let E=M+e/D2R*sind(M);for(let k=0;k<6;k++)E-=(E-e/D2R*sind(E)-M)/(1-e*cosd(E));
 const x=a*(cosd(E)-e),y=a*Math.sqrt(1-e*e)*sind(E),p=w-O;const X=x*cosd(p)-y*sind(p),Y=x*sind(p)+y*cosd(p);return[X*cosd(O)-Y*cosd(i)*sind(O),X*sind(O)+Y*cosd(i)*cosd(O),Y*sind(i)]}
const fromEcl=(x,y,z)=>{const e=23.4393,Y=y*cosd(e)-z*sind(e),Z=y*sind(e)+z*cosd(e);return[norm(Math.atan2(Y,x)/D2R),Math.atan2(Z,Math.hypot(x,Y))/D2R]};
const ecl=(lon,lat)=>fromEcl(cosd(lat)*cosd(lon),cosd(lat)*sind(lon),sind(lat));
const planetAt=(n,ms)=>{const d=dayNo(ms),p=around(n,d),e=around('EARTH',d);return fromEcl(p[0]-e[0],p[1]-e[1],p[2]-e[2])};
const sunLon=d=>{const g=357.529+.98560028*d;return norm(280.459+.98564736*d+1.915*sind(g)+.02*sind(2*g))};
const sunAt=ms=>ecl(sunLon(dayNo(ms)),0);
function moonEcl(d){const L=218.316+13.176396*d,M=134.963+13.064993*d,F=93.272+13.22935*d,D=297.85+12.190749*d,S=357.529+.985600*d;return[norm(L+6.289*sind(M)+1.274*sind(2*D-M)+.658*sind(2*D)+.214*sind(2*M)-.186*sind(S)-.114*sind(2*F)),5.128*sind(F)+.281*sind(M+F)+.278*sind(M-F)]}
const moonAt=ms=>ecl(...moonEcl(dayNo(ms)));
const moonPhase=ms=>norm(moonEcl(dayNo(ms))[0]-sunLon(dayNo(ms))); // 0 new, 90 first quarter, 180 full
// Height above the horizon and compass direction
function seen([ra,dec],ms){const h=norm(280.46062+360.98564737*dayNo(ms)+HOMELON)-ra,alt=Math.asin(sind(dec)*sind(HOMELAT)+cosd(dec)*cosd(HOMELAT)*cosd(h))/D2R;return{alt,az:norm(Math.atan2(-sind(h),Math.tan(dec*D2R)*cosd(HOMELAT)-sind(HOMELAT)*cosd(h))/D2R)}}
const SHAPES=[
['ORION',[[88.79,7.41],[78.63,-8.2],[81.28,6.35],[83,-.3],[84.05,-1.2],[85.19,-1.94],[86.94,-9.67],[83.78,9.93]],[[0,2],[2,3],[3,4],[4,5],[5,0],[3,1],[5,6],[7,0],[7,2],[1,6]]],
['BIG DIPPER',[[165.93,61.75],[165.46,56.38],[178.46,53.69],[183.86,57.03],[193.51,55.96],[200.98,54.93],[206.89,49.31]],[[0,1],[1,2],[2,3],[3,0],[3,4],[4,5],[5,6]]],
['CASSIOPEIA',[[2.29,59.15],[10.13,56.54],[14.18,60.72],[21.45,60.24],[28.6,63.67]],[[0,1],[1,2],[2,3],[3,4]]],
['GEMINI',[[113.65,31.89],[116.33,28.03],[100.98,25.13],[95.74,22.51],[99.43,16.4],[110.03,21.98],[106.03,20.57]],[[0,2],[2,3],[1,5],[5,6],[6,4],[0,1]]],
['TAURUS',[[68.98,16.51],[65.73,17.54],[64.95,15.63],[67.15,19.18],[81.57,28.61],[84.41,21.14],[60.17,12.49]],[[0,2],[2,1],[1,3],[3,4],[0,5],[2,6]]],
['LEO',[[152.09,11.97],[151.83,16.76],[154.99,19.84],[154.17,23.42],[148.19,26.01],[146.46,23.77],[168.53,20.52],[177.26,14.57],[168.56,15.43]],[[0,1],[1,2],[2,3],[3,4],[4,5],[2,6],[6,7],[7,8],[8,0],[6,8]]],
['CYGNUS',[[310.36,45.28],[305.56,40.26],[292.68,27.96],[311.55,33.97],[296.24,45.13],[299.08,35.08]],[[0,1],[1,5],[5,2],[3,1],[1,4]]],
['LYRA',[[279.23,38.78],[281.19,37.61],[283.63,36.9],[284.74,32.69],[282.52,33.36]],[[0,1],[1,2],[2,3],[3,4],[4,1]]],
['SCORPIUS',[[247.35,-26.43],[245.3,-25.59],[240.08,-22.62],[241.36,-19.81],[239.71,-26.11],[248.97,-28.22],[252.54,-34.29],[252.97,-38.05],[253.65,-42.36],[258.04,-43.24],[264.33,-43],[265.62,-39.03],[263.4,-37.1]],[[0,1],[1,2],[2,3],[2,4],[0,5],[5,6],[6,7],[7,8],[8,9],[9,10],[10,11],[11,12]]]];
const middle=s=>{let x=0,y=0,z=0;for(const[r,d]of s[1]){x+=cosd(d)*cosd(r);y+=cosd(d)*sind(r);z+=sind(d)}return[norm(Math.atan2(y,x)/D2R),Math.atan2(z,Math.hypot(x,y))/D2R]};
