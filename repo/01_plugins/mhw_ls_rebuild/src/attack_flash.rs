use core::sync::atomic::{AtomicU32, Ordering};
use forge::imgui::{color::color, context, draw::DrawList};
use forge::sys::imgui::ImVec2;

static SAMPLE: [AtomicU32; 14] = [const { AtomicU32::new(0) }; 14];
static KIND: AtomicU32 = AtomicU32::new(0);
static STALE_MS: AtomicU32 = AtomicU32::new(0);
static CREST_AGE: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
unsafe extern "C" fn ml_attack_flash(args: *const [f32; 14], kind: u32) {
    if kind!=2 { CREST_AGE.store(0,Ordering::Relaxed); }
    if kind != 0 {
        for (dst, val) in SAMPLE.iter().zip(unsafe { &*args }) {
            dst.store(val.to_bits(), Ordering::Relaxed);
        }
        STALE_MS.store(0, Ordering::Relaxed);
    }
    KIND.store(kind, Ordering::Release);
}

fn envelope(age: f32, keys: &[(f32, f32)]) -> f32 {
    for k in keys.windows(2) {
        if age <= k[1].0 {
            let t = ((age - k[0].0) / (k[1].0 - k[0].0)).clamp(0., 1.);
            return k[0].1 + (k[1].1 - k[0].1) * t;
        }
    }
    0.
}

pub fn draw() {
    let kind = KIND.load(Ordering::Acquire);
    if kind == 0 { return; }
    let io = context::get_io();
    if STALE_MS.fetch_add((io.DeltaTime * 1000.).clamp(1., 100.) as u32, Ordering::Relaxed) >= 85 { return; }
    let [x0,y0,z0,x1,y1,z1,lo,hi,focal,age,front,speed,_,_] =
        core::array::from_fn(|i| f32::from_bits(SAMPLE[i].load(Ordering::Relaxed)));
    let size = io.DisplaySize;
    let dl = DrawList::foreground();
    if kind==2 {
        let stroke=super::stroke::Stroke{
            a:ImVec2::new(x0*size.x,y0*size.y),
            b:ImVec2::new(x1*size.x,y1*size.y),z0,z1,lo,hi,focal:focal*size.y,
        };
        // Show the crest crossing the tip even when several simulation
        // updates arrive together. The afterglow returns to simulation time.
        let previous=f32::from_bits(CREST_AGE.load(Ordering::Relaxed));
        let shown=age.min(previous+1.1+0.28*previous);
        CREST_AGE.store(shown.to_bits(),Ordering::Relaxed);
        stroke.draw(&dl,shown,0,13,0.,front+(age-shown)*speed,speed);
        return;
    }
    let bloom=envelope(age, &[(0.,0.94),(1.,1.),(3.,0.38),(5.,0.08),(8.,0.)]);
    let residue=envelope(age, &[(0.,0.85),(5.,0.78),(9.,0.34),(19.,0.09),(24.,0.)]);
    let depth = |u:f32| z0 + (z1-z0)*u;
    let point = |t:f32| {
        let u = ((t-lo)/(hi-lo)).clamp(0.,1.);
        let s = u*z1/depth(u);
        ImVec2::new((x0+(x1-x0)*s)*size.x, (y0+(y1-y0)*s)*size.y)
    };
    for i in 0..36 {
        let start=(i as f32/36.).max(lo);
        let end=((i+1) as f32/36.).min(hi);
        if end<=start {continue;}
        let t=(start+end)*0.5;
        let scale=(focal.abs()*size.y/depth((t-lo)/(hi-lo))).clamp(0.,4.);
        let center=if age<2. {0.59} else {0.50};
        let shape=(1.-((t-center)/if t<center {center} else {1.-center}).abs()).max(0.);
        let a=point(start);
        let b=point(end);
        let diameter=62.*scale*shape*bloom;
        if diameter > 0.4 {
            for (w,alpha,rgb) in [(1.,31.,(255,67,48)),(0.75,65.,(255,100,76)),(0.55,116.,(255,165,128)),
                                 (0.40,191.,(255,212,176)),(0.29,247.,(255,246,227)),(0.17,255.,(255,255,252))] {
                dl.add_line(a,b,color(rgb.0,rgb.1,rgb.2,(alpha*(bloom*2.).min(1.)) as u8),(w*diameter).max(0.6));
            }
        }
        let grain=((i*17+i*i*3)%31) as f32/30.;
        let light=1.22*residue*(0.38+0.62*shape)*(0.55+0.45*grain);
        if light > 0.012 {
            dl.add_line(a,b,color(255,76,53,(176.*light) as u8),(scale*(3.+6.*residue)).max(0.9));
            dl.add_line(a,b,color(255,207,166,(225.*light) as u8),(scale*(1.+2.*residue)).max(0.65));
        }
    }
}
