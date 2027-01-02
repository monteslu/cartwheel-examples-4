// The saddle panel folds over the back of the hips. Cut the dart and
// the stretch insert in bind space so they keep their shape when the
// rider compresses or transfers weight between the two trucks.
export function hide(TSL, a, fabric, team, face, eye, natural, scuff, close) {
  const { vec3, positionWorld, dot, cross, length, max, min, abs, sign, clamp,
    smoothstep, mix, dFdx, dFdy } = TSL;
  const x=abs(a.x);
  const arm=smoothstep(.131,.741,fabric.x);
  const away=smoothstep(.014,.071,a.z.negate());
  const pixel=clamp(max(length(dFdx(a)),length(dFdy(a))).mul(.446),.00084,.018).toVar();
  const cut = (d,r) => smoothstep(pixel.negate(),pixel,abs(d).sub(r)).oneMinus()
    .mul(min(1,TSL.float(r*1.51).div(pixel)));
  const belt=a.y.sub(1.039).add(a.z.mul(.167)).add(x.mul(.13));
  const lumbar=smoothstep(-.174,-.123,belt).mul(smoothstep(-.016,.021,belt).oneMinus())
    .mul(away).mul(arm.oneMinus()).toVar();
  const waist=a.y.sub(.967).add(a.z.mul(.082)).sub(x.mul(.238)).sub(x.mul(x).mul(.39));
  const shape=x.sub(.161).add(waist.mul(.233)).add(a.z.mul(.12));
  const line=waist.add(smoothstep(-.084,.026,shape).mul(.013)).toVar();
  const saddle=smoothstep(-.003,.003,line).oneMinus().mul(lumbar);
  const pad=smoothstep(-.016,-.003,line).oneMinus().mul(lumbar);
  const inset=smoothstep(-.016,-.004,shape).mul(lumbar);
  const seamArea=lumbar.mul(smoothstep(.104,.169,x).oneMinus());
  const piping=cut(line,.00217).mul(seamArea);
  const needle=max(cut(line.add(.006),.00117),cut(line.add(.011),.00104)).mul(seamArea);
  const welting=cut(line.sub(.0063),.0031).mul(seamArea);
  const grip=smoothstep(-.037,.021,waist).mul(lumbar);
  const seatFold=waist.add(.019).add(natural.g.mul(.0067));
  const grain=natural.r.mul(.463).add(scuff.b.mul(.297)).add(close.g.mul(.173));
  const stretch=clamp(grain.mul(.331).add(.968),.68,1.18);
  const abrasion=smoothstep(.041,.219,grain.add(scuff.g.mul(.283))).mul(pad);
  const buff=vec3(.031,.035,.041).mul(stretch).add(vec3(.048,.037,.022).mul(abrasion));
  const suede=mix(vec3(.017,.02,.024),buff,pad);
  const insert=vec3(.022,.029,.044).mul(stretch);
  const panel=mix(suede,insert,inset);
  const cords=mix(vec3(.343,.271,.191),vec3(.134,.117,.111),scuff.g.add(.5));
  const tone=mix(panel,cords,clamp(needle.mul(.837).add(welting.mul(.331)),0,1))
    .mul(piping.mul(.72).oneMinus());

  // Sew a low-profile shoulder slider into the sleeve above the
  // biceps. Its rail wraps around the shoulder with the leather. Use
  // distance along the arm to keep the cap clear of the race number.
  const span=fabric.y.mul(.724).sub(.166);
  const aperture=smoothstep(1.173,1.224,x.mul(.689).add(a.y.mul(.724))).mul(arm);
  const shell=a.z.add(.009).add(span.mul(.113));
  const plate=length(TSL.vec2(span.mul(.703),shell)).sub(.0543);
  const mount=smoothstep(.006,.014,plate).oneMinus().mul(aperture);
  const lip=cut(plate,.0031).mul(aperture);
  const pin=cut(plate.sub(.0071),.0013).mul(aperture);
  const skim=smoothstep(-.021,-.014,plate).oneMinus().mul(aperture);
  const slot=shell.add(span.mul(.247));
  const vent=cut(slot,.0057).mul(skim);
  const mould=mix(team.mul(.117),vec3(.039,.047,.062),.79).mul(stretch);
  const graphite=mix(mould,vec3(.027,.029,.033),skim).mul(scuff.r.mul(.719).add(1));
  const cuffBand=mix(graphite,team.mul(.612).add(.047),lip).mul(vent.mul(.817).oneMinus());
  const armour=mix(cuffBand,cords,pin);
  const plating=mount.mul(.0021).add(lip.mul(.00197)).add(skim.mul(.0023))
    .sub(vent.mul(.00329)).add(pin.mul(.00089));

  // Pull the sleeve a little over the folded elbow. Long wrinkles fan
  // out of a tighter pinch, crossing the diagonal gusset on the wrist.
  const cuff=x.sub(.421).add(a.y.sub(1.284).mul(-.517)).add(a.z.mul(.429));
  const sleeve=smoothstep(-.144,-.038,cuff).mul(smoothstep(.021,.117,cuff).oneMinus()).mul(arm);
  const underarm=cuff.add(natural.b.mul(.013)).add(a.x.mul(.026));
  const pinch=underarm.add(.013).add(a.z.mul(.377));
  const dart=underarm.sub(.031).add(a.y.sub(1.24).mul(.26));
  const seam=max(cut(underarm,.0033),cut(pinch,.0038)).mul(sleeve);
  const pull=cut(dart,.0094).mul(sleeve);
  const joint=cut(underarm.add(.041),.0056).mul(sleeve);
  const shadow=clamp(seam.mul(.539).add(pull.mul(.214)).add(joint.mul(.41))
    .add(grip.mul(.163)),0,.741);
  const fade=smoothstep(.0029,.013,pixel).oneMinus();
  const height=cut(line,.0051).mul(seamArea).mul(-.00191).add(welting.mul(.00137))
    .add(cut(seatFold,.0067).mul(.00141).mul(lumbar)).add(needle.mul(.00036))
    .sub(seam.mul(.00274)).add(pull.mul(.00291)).sub(joint.mul(.00257))
    .add(plating).add(natural.x.mul(.00174)).add(scuff.y.mul(.00039)).add(close.z.mul(.00018)).toVar();

  // Convert millimetres into a surface gradient using the *posed*
  // triangles. The glint follows folds even in a deep hand slide.
  const dx=dFdx(positionWorld), dy=dFdy(positionWorld);
  const row=cross(dy,face), column=cross(face,dx);
  const det=dot(dx,row);
  const steep=row.mul(dFdx(height)).add(column.mul(dFdy(height))).mul(sign(det))
    .div(max(.00000017,abs(det)));
  const weight=smoothstep(.071,.251,abs(dot(face,eye))).mul(fade);
  const gradient=steep.div(max(1,length(steep).mul(2.41))).mul(weight);
  return {tone,gradient,shadow,armour,mount,patch:clamp(saddle.add(needle).add(welting).add(inset.mul(.629)),0,1)};
}
