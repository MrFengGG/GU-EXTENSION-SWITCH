use forge::imgui::{color::color, draw::DrawList};
use forge::sys::imgui::{ImVec2, ImDrawList_PrimReserve, ImDrawList_PrimVtx, igGetFontTexUvWhitePixel};

fn ease(x:f32)->f32 {
    let t=x.clamp(0.,1.);
    t*t*(3.-2.*t)
}

fn noise(index:usize, seed:u32)->f32 {
    let x=(index as u32).wrapping_add(seed).wrapping_mul(0x45d9f3b);
    let y=(x^(x>>16)).wrapping_mul(0x45d9f3b);
    ((y^(y>>16))&1023) as f32/1023.
}

pub struct Stroke {
    pub a: ImVec2,
    pub b: ImVec2,
    pub z0:f32,
    pub z1:f32,
    pub lo:f32,
    pub hi:f32,
    pub focal:f32,
}

#[derive(Clone,Copy)]
struct Light {
    core:f32,
    energy:f32,
    emission:f32,
}

const SEGMENTS:usize=56;

// Blur the projected emission along the cut. Two binomial passes at
// different radii keep the halo continuous as the white filament erodes.
fn blur(light:&[Light;SEGMENTS+1],i:usize,stride:usize)->f32 {
    let tap=|offset:usize| {
        let j=offset*stride;
        light[i.saturating_sub(j)].emission+light[(i+j).min(SEGMENTS)].emission
    };
    (20.*light[i].emission+15.*tap(1)+6.*tap(2)+tap(3))/64.
}

impl Stroke {
    // t follows the original blade path even when the camera clips one end.
    fn project(&self,t:f32)->(ImVec2,f32) {
        let u=((t-self.lo)/(self.hi-self.lo)).clamp(0.,1.);
        let z=self.z0*(1.-u)+self.z1*u;
        let s=u*self.z1/z;
        (ImVec2::new(self.a.x+(self.b.x-self.a.x)*s,self.a.y+(self.b.y-self.a.y)*s),
         (self.focal.abs()/z).min(3.5))
    }

    pub fn draw(&self, dl:&DrawList, age:f32, rank:u32, seed:u32, origin:f32, front:f32, speed:f32) {
        let helm=rank==0;
        let start=if helm {self.lo.max(front)} else {self.lo};
        if start>=self.hi {return;}
        let dx=self.b.x-self.a.x;
        let dy=self.b.y-self.a.y;
        let length2=dx*dx+dy*dy;
        if length2<1. {return;}
        let mut length=dx.abs().max(dy.abs());
        for _ in 0..3 {length=0.5*(length+length2/length);}
        let nx=-dy/length;
        let ny=dx/length;
        let white=rank==1;
        let tint=if white {(139,181,255)} else {(255,29,51)};
        let shoulder=if white {(224,242,255)} else {(255,106,107)};
        let at=|p:ImVec2,w:f32|ImVec2::new(p.x+nx*w,p.y+ny*w);
        let sample=|t:f32| {
            let cell=t*if helm {10.} else {17.};
            let k=cell as usize;
            let mix=ease(cell-k as f32);
            let grain=noise(k,seed)*(1.-mix)+noise(k+1,seed)*mix;
            let local=if helm {(t-front)/speed} else {age};
            let ends=if helm {ease(t/0.13)*ease((1.-t)/0.18)}
                     else {ease(t/0.12)*ease((1.-t)/0.12)};
            let pass=if helm {ease(local/1.17)} else {ease((age+0.5)/2.2)};
            let wake=if helm {1./(1.+0.39*(local-1.28).max(0.))}
                     else {1./(1.+0.28*(age-2.).max(0.))};
            let hotspot=if helm {1.} else {1.-0.77*ease((t-origin).abs()/0.24)};
            // Narrow the travelling crest as it reaches the blade tip. Keep
            // the fine trailing filament and the world-space endpoint intact.
            let peak=if helm {46.*pass*wake*wake*(0.28+0.72*ease(t/0.42))}
                     else {11.*pass*wake*wake*hotspot};
            let ignition=if helm {ease(local/0.42)} else {0.45+0.55*pass};
            let life=if helm {57.-21.*t} else {55.-11.*(t-origin).abs()};
            let decay=ease((life-local)/life);
            let erosion=ease((local-6.)/23.);
            let filament=1.-erosion*ease((0.46-grain)/0.43);
            let energy=ends*ignition*decay*filament;
            let radius=peak*(0.79+0.15*grain)+(0.53+1.08*decay)*filament*decay;
            // Hot portions continue to illuminate the wake after the core
            // falls below a pixel. Avoid switching whole sections on or off.
            let tail=ease((life+7.-local)/(life+4.));
            let emission=ends*ignition*tail*(0.58+0.42*filament)*
                (0.64+0.27*grain+0.45*(peak/10.).min(1.));
            Light{core:radius*ends,energy,emission}
        };

        // Equal screen intervals keep the blur uniform in oblique views.
        // Invert the perspective divide before reading world-space noise.
        let first=self.project(start).0;
        let coverage=((self.b.x-first.x)*dx+(self.b.y-first.y)*dy)/length2;
        let material=|i:usize| {
            let s=1.-coverage*(1.-i as f32/SEGMENTS as f32);
            let u=s*self.z0/(self.z1*(1.-s)+self.z0*s);
            self.lo+(self.hi-self.lo)*u
        };
        let light:[Light;SEGMENTS+1]=core::array::from_fn(|i|sample(material(i)));
        let pixel=(self.focal.abs()*0.0011).clamp(0.65,2.5);
        let stride=(22.*pixel*SEGMENTS as f32/(coverage*length).max(1.)+0.5).clamp(1.,4.) as usize;
        // Adjacent strips share vertex positions and RGBA values. Both the
        // incandescent center and the broad halo remain smooth at any angle.
        const BANDS:usize=12;
        let uv=unsafe {igGetFontTexUvWhitePixel()};
        unsafe {ImDrawList_PrimReserve(dl.raw(),(SEGMENTS*BANDS*6) as i32,(SEGMENTS*BANDS*6) as i32);}
        let mut previous=[(self.a,0u32);BANDS+1];
        for i in 0..=SEGMENTS {
            let t=material(i);
            let (p,scale)=self.project(t);
            let l=light[i];
            let near=blur(&light,i,1);
            let far=blur(&light,i,stride*2);
            let core=(l.core*scale).max(0.42);
            let spread=if helm {0.64+0.36*ease(t/0.36)} else {1.};
            let halo=core*0.68+pixel*(6.+21.*near)*spread;
            let hot=l.energy.clamp(0.,1.);
            let inner=|light:f32,opacity:f32| {
                let edge=|v:u8| (v as f32+(255.-v as f32)*light) as u8;
                color(edge(shoulder.0),edge(shoulder.1),edge(shoulder.2),opacity as u8)
            };
            let center=inner((hot*1.42).min(1.),255.*hot+117.*near*(1.-hot));
            let profile=[
                (0.,center),
                (core*0.58,inner(hot,212.*hot+40.*near)),
                (core+halo*0.055,inner(0.63*hot,143.*hot+84.*near)),
                (core+halo*0.21,color(shoulder.0,shoulder.1,shoulder.2,(119.*near+57.*far) as u8)),
                (core+halo*0.54,color(tint.0,tint.1,tint.2,(73.*near+46.*far) as u8)),
                (core+halo*1.14+6.*pixel,color(tint.0,tint.1,tint.2,(46.*far) as u8)),
                (core+halo*2.25+23.*pixel,color(tint.0,tint.1,tint.2,0)),
            ];
            let mut row=[(p,0u32);BANDS+1];
            for (j,(radius,ink)) in profile.into_iter().enumerate(){
                row[6-j]=(at(p,-radius),ink);
                row[6+j]=(at(p,radius),ink);
            }
            if i!=0 {
                for j in 0..BANDS {
                    let a=previous[j];
                    let b=previous[j+1];
                    let c=row[j+1];
                    let d=row[j];
                    for (pos,ink) in [a,b,c,a,c,d] {
                        unsafe {ImDrawList_PrimVtx(dl.raw(),pos,uv,ink);}
                    }
                }
            }
            previous=row;
        }
        // Fine, staggered filaments flank the initial Iai flash.
        if !helm && age<12. {
            for i in 0..18 {
                let t=(i as f32+noise(i,seed+84))/18.;
                let end=(t+0.025+0.07*noise(i,seed+95)).min(self.hi);
                if end<=start || t>=self.hi {continue;}
                let (p,scale)=self.project(t.max(start));
                let (q,far)=self.project(end);
                let sign=if i%2==0 {-1.} else {1.};
                let offset=sign*(11.+noise(i,seed+91)*12.)*(1.-0.045*age);
                let intensity=ease((12.-age)/9.)*(0.3+0.7*noise(i,seed+93));
                dl.add_line(at(p,offset*scale),at(q,offset*far),color(255,248,232,(206.*intensity) as u8),scale.max(0.8));
            }
        }
        for i in 0..56 {
            let t=(i as f32+noise(i,seed+31))/56.;
            if t<start || t>self.hi {continue;}
            let (p,scale)=self.project(t);
            let passed=if helm {(t-front)/speed} else {age};
            let u=(passed-2.-noise(i,seed+42)*17.)/(11.+noise(i,seed+35)*23.);
            if !(0.0..1.0).contains(&u) {continue;}
            let light=ease(u*7.)*ease(1.-u)*ease((51.-passed)/19.);
            let drift=(noise(i,seed+19)-0.5)*(7.+u*26.)*scale;
            let r=scale*(0.58+noise(i,seed+55)*1.35);
            let spark=at(p,drift);
            let end=ImVec2::new(spark.x+ny*r*2.,spark.y-nx*r*2.);
            dl.add_line(spark,end,color(tint.0,tint.1,tint.2,(69.*light) as u8),(r*2.6).max(1.));
            dl.add_line(spark,end,color(255,228,195,(248.*light) as u8),r.max(0.85));
        }
    }
}
