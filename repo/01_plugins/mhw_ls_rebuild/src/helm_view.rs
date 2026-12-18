use core::sync::atomic::{AtomicU32, Ordering};
use forge::imgui::{color::color, context, draw::DrawList};
use forge::sys::imgui::ImVec2;

const LIMIT: usize = 416;
static ROWS: [[AtomicU32; 5]; LIMIT] =
    [const { [const { AtomicU32::new(0) }; 5] }; LIMIT];
static REV: AtomicU32 = AtomicU32::new(0);
static COUNT: AtomicU32 = AtomicU32::new(0);
static AGE_MS: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
unsafe extern "C" fn ml_helm_wire(lines: *const [u32; 5], n: u32) {
    REV.fetch_add(1, Ordering::AcqRel);
    let n = (n as usize).min(LIMIT);
    for (i, dst) in ROWS[..n].iter().enumerate() {
        for (cell,value) in dst.iter().zip(unsafe { &*lines.add(i) }) {
            cell.store(*value, Ordering::Relaxed);
        }
    }
    COUNT.store(n as u32, Ordering::Relaxed);
    AGE_MS.store(0, Ordering::Relaxed);
    REV.fetch_add(1, Ordering::Release);
}

pub fn draw() {
    let version=REV.load(Ordering::Acquire);
    let n=COUNT.load(Ordering::Relaxed) as usize;
    if n==0 || version&1!=0 {return;}
    let io=context::get_io();
    if AGE_MS.fetch_add((io.DeltaTime*1000.).clamp(1.,100.) as u32,Ordering::Relaxed)>90 {return;}
    let mut snapshot=[[0u32;5];LIMIT];
    for (dst,src) in snapshot[..n].iter_mut().zip(&ROWS[..n]) {
        *dst=core::array::from_fn(|k| src[k].load(Ordering::Relaxed));
    }
    core::sync::atomic::fence(Ordering::Acquire);
    if version!=REV.load(Ordering::Relaxed) {return;}
    let dl=DrawList::foreground();
    let size=io.DisplaySize;
    let px=(size.y/720.).clamp(0.85,3.);
    for &[x0,y0,x1,y1,ink] in &snapshot[..n] {
        let a=ImVec2::new(f32::from_bits(x0)*size.x,f32::from_bits(y0)*size.y);
        let b=ImVec2::new(f32::from_bits(x1)*size.x,f32::from_bits(y1)*size.y);
        let (r,g,bv,alpha,thick)=match ink {
            0 => (42,244,237,245,1.55),
            1 => (255,173,46,255,1.9),
            2 => (42,244,237,69,0.9),
            3 => (255,173,46,112,1.0),
            5 => (206,133,255,245,2.0),
            _ => (255,255,255,245,1.15),
        };
        if ink<2 || ink==4 || ink==5 {dl.add_line(a,b,color(15,24,33,155),px*(thick+1.4));}
        dl.add_line(a,b,color(r,g,bv,alpha),px*thick);
    }
}
