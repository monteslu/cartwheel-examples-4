// The orange and blue bars are temporary paint on the original road.
// Keep its crown, join seams, worn wheel paths and cast shadows. Feeding
// the distances at the strip corners avoids a second coplanar surface.
export function chalk({TSL,p},road,q,pixel,tread,beds,fines,rough,stone,wear) {
  const {attribute,abs,min,max,clamp,mix,vec3,smoothstep}=TSL;
  const cut=attribute('cutLine','vec4');
  const area=clamp(pixel.mul(.4),.003,.32).toVar();
  return TSL.Fn(()=>{
  const colour=road.toVar();
  // Only Slide Jam sends a negative finish distance.
  TSL.If(p.echo.w.lessThan(0),()=>{
    const chip=fines.g.mul(.029).add(rough.b.mul(.021)).add(tread.z.mul(.042));
    const along=abs(q.x).add(chip);
    const bars=d=>smoothstep(area.negate(),area,d.add(chip)).oneMinus();
    const start=bars(abs(cut.x).sub(.27));
    const end=bars(min(abs(cut.y),abs(cut.z)).sub(.262));
    // Project an arrow down each lane two strides before the start.
    const dx=q.x.sub(TSL.sign(q.x).mul(1.91)).mul(cut.w);
    const base=abs(cut.x.add(4.34));
    const rank=abs(dx.sub(.838).add(base.mul(.663))).sub(.245);
    const tip=max(rank,base.sub(2.27));
    const arrow=bars(min(tip,max(base.sub(.326),abs(dx.add(.483)).sub(1.036))));
    const wall=bars(abs(along.sub(3.588)).sub(.128));
    const cutIn=bars(max(cut.x.negate(),cut.y));
    const blue=bars(max(cut.y.negate(),cut.z));
    const depth=abs(q.x).sub(2.843);
    const hatched=bars(max(abs(depth).sub(.513),abs(cut.y.add(cut.z).mul(.5).add(depth.mul(2.173))).sub(.514)));
    const hot=max(arrow,max(start,cutIn.mul(wall)));
    const cool=max(hatched,max(end,blue.mul(wall)));
    const edge=bars(along.sub(3.737));
    // Mineral dust, pieces missing where the grain was loose and
    // thinner coverage on old repairs, down to the same exposed chips.
    const grit=stone.mul(.872).add(.727).add(tread.a.mul(.223)).add(fines.x.mul(.236));
    const flake=smoothstep(-.387,-.071,rough.b.add(fines.r.mul(.548)).add(beds.a.mul(.269)));
    const coverage=max(hot,cool).mul(edge).mul(wear.mul(.329).oneMinus()).mul(flake.mul(.749).add(.214));
    const paint=mix(vec3(1.429,.179,.029),vec3(.021,.854,1.217),cool);
    colour.assign(mix(colour,paint.mul(grit),clamp(coverage,0,1)));
  });
  // The three narrower timing tapes are only laid out for Knockout.
  // Feed the stations from the race so a speed check always happens
  // on the stripe. White edges and the orange safety triangles are
  // abraded by the same stones as the existing road paint.
  TSL.If(p.echo.z.lessThan(0),()=>{
    const rel=q.y.sub(vec3(p.echo.xy,p.echo.z.negate())).toVar();
    const d=TSL.select(abs(rel.x).lessThan(abs(rel.y)),rel.x,rel.y);
    const mark=TSL.select(abs(rel.z).lessThan(abs(d)),rel.z,d).toVar();
    const chip=rough.r.mul(.031).add(fines.w.mul(.027)).add(tread.x.mul(.017));
    const bars=d=>smoothstep(area.negate(),area,d.add(chip)).oneMinus();
    const stripe=bars(abs(mark).sub(.271));
    const edge=bars(abs(abs(mark).sub(.441)).sub(.069));
    const side=abs(q.x).sub(3.812);
    const flags=bars(max(abs(mark.add(2.98)).add(side.mul(-1.282)).sub(1.74),mark.add(.58)));
    const ink=mix(vec3(1.108,.174,.032),vec3(.893,.84,.788),stripe);
    const sand=stone.mul(.751).add(.671).add(tread.y.mul(.184)).add(fines.z.mul(.146));
    const flake=smoothstep(-.437,-.052,rough.r.add(fines.w.mul(.418)).add(beds.g.mul(.282)));
    const fresh=max(stripe,max(edge,flags)).mul(bars(side)).mul(wear.mul(.742).oneMinus()).mul(flake.mul(.68).add(.206));
    colour.assign(mix(colour,ink.mul(sand),clamp(fresh,0,1)));
  });
  // Two rows of 45 cm checks start at the scoring beam. The same
  // stone chips cut both edges of each brush stroke. Fade the
  // pattern into its average colour before it can alias at distance.
  const dy=q.y.sub(abs(p.echo.w)).sub(.45);
  TSL.If(abs(dy).lessThan(.94),()=>{
    const ragged=fines.x.mul(.016).add(rough.g.mul(.018)).add(tread.z.mul(.008));
    const tip=area.negate();
    const side=abs(q.x).sub(4.05);
    const mask=smoothstep(tip,area,max(abs(dy).sub(.45),side).add(ragged)).oneMinus();
    const u=TSL.fract(q.x.add(ragged).div(.9).add(.25));
    const notch=abs(u.sub(.5)).sub(.25).mul(.9);
    const column=smoothstep(tip,area,notch);
    const row=smoothstep(tip,area,dy.add(ragged));
    const flag=mix(column.oneMinus(),column,row);
    const tone=mix(flag,.5,smoothstep(.14,.36,pixel));
    const ivory=mix(vec3(.014,.019,.027),vec3(.852,.81,.706),tone);
    const sand=stone.mul(1.216).add(.665).add(tread.y.mul(.139)).add(fines.z.mul(.143));
    const loss=rough.b.add(fines.w.mul(.667)).add(beds.y.mul(.246)).sub(wear.mul(.618));
    const pigment=smoothstep(-.58,-.173,loss).mul(.232).add(.723);
    const paint=ivory.mul(sand).mul(wear.mul(.427).oneMinus());
    colour.assign(mix(colour,paint,pigment.mul(mask)));
  });
  return colour;
  })();
}
