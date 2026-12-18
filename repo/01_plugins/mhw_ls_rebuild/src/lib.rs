//! Clean host shim: no legacy controller, private motion data or hit rewrites.
#![no_std]
use core::sync::atomic::{AtomicU32,Ordering};
use forge::log::prelude::*;
static BASE:AtomicU32=AtomicU32::new(0);
unsafe extern "C" {fn ml_install(base:u32)->u32;fn ml_pad_refresh();}

#[forge::hook(offset=0x003D_E064)]
fn sample_pad(object:u32)->u32{
    let value=original!(object);
    if BASE.load(Ordering::Relaxed)!=0 {unsafe{ml_pad_refresh();}}
    value
}
#[forge::entry]
fn main(){
    let base=forge::mem::text_addr();
    #[cfg(all(not(ml_animation_preview),not(ml_world_combat)))]
    info!("[ml-rebuild] build=rebuild-b4 native_thrust_transitions=1 legacy_assets=0 scope=fade_step");
    #[cfg(ml_world_combat)]
    info!("[ml-rebuild] build=independent-world-style controller=v1.1");
    #[cfg(ml_world_audio_probe)]
    info!("[ml-rebuild] audio-probe-only=1 independent_entry_deploy=0");
    #[cfg(ml_world_fx_probe)]
    info!("[ml-rebuild] fx-probe-only=1 independent_entry_deploy=0");
    #[cfg(ml_world_presentation)]
    info!("[ml-rebuild] World Style v1.3 (Win) / by_幼刀CDD&GPT 2026/12/13");
    #[cfg(all(ml_animation_preview,not(ml_attachment_preview)))]
    info!("[ml-rebuild] build=body-preview-1 scope=animation_probe combat_ready=0");
    #[cfg(ml_attachment_preview)]
    info!("[ml-rebuild] build=attachment-preview-1 scope=attachment_probe combat_ready=0");
    let installed=unsafe{ml_install(base)};
    if installed==0 {error!("[ml-rebuild] native guards rejected; controller remains inactive");return;}
    BASE.store(base,Ordering::Relaxed);
    forge::install_hook!(base,sample_pad);
    info!("[ml-rebuild] installed independent World style");
}

#[cfg(all(ml_world_combat, not(ml_switch_no_imgui)))]
mod credit;

#[cfg(all(ml_world_combat, ml_switch_no_imgui))]
mod no_imgui_stubs {
    #[unsafe(no_mangle)]
    extern "C" fn ml_world_credit() {}
    #[unsafe(no_mangle)]
    extern "C" fn ml_gauge_glow(_value: u32) {}
    #[unsafe(no_mangle)]
    extern "C" fn ml_publish_mouth(_position: u32, _radii: u32, _pulse: u32) {}
    #[unsafe(no_mangle)]
    unsafe extern "C" fn ml_iai_line(_args: *const [f32; 12], _rank: u32) {}
    #[unsafe(no_mangle)]
    unsafe extern "C" fn ml_attack_flash(_args: *const [f32; 14], _kind: u32) {}
}

#[cfg(all(ml_world_combat, not(ml_switch_no_imgui)))]
static GAUGE_GLOW: AtomicU32 = AtomicU32::new(0);

#[cfg(all(ml_world_combat, not(ml_switch_no_imgui)))]
#[unsafe(no_mangle)]
extern "C" fn ml_gauge_glow(value: u32) {
    GAUGE_GLOW.store(value, Ordering::Relaxed);
}

#[cfg(all(ml_world_combat, not(ml_switch_no_imgui)))]
#[forge::imgui_free_render]
fn draw_gauge_glow() {
    use forge::imgui::{color::color, context, draw::DrawList};
    use forge::sys::imgui::ImVec2;
    #[cfg(ml_world_presentation)]
    { mouth_flash::draw(); iai_line::draw(); attack_flash::draw(); }
    credit::draw();
    let value = GAUGE_GLOW.swap(0, Ordering::Relaxed);
    if value == 0 { return; }
    let size = context::get_io().DisplaySize;
    let scale = (size.x / 640.0).min(size.y / 360.0);
    // This overlay only has coordinates for the stock 16:9 HUD layout.
    if (size.x * 9.0 - size.y * 16.0).abs() > 16.0 { return; }
    let left = (size.x - 640.0 * scale) * 0.5;
    let top = (size.y - 360.0 * scale) * 0.5;
    let width = 48.0 * (value >> 8) as f32 / 100.0;
    let dl = DrawList::foreground();
    dl.add_rect_filled(ImVec2::new(left+64.0*scale, top+38.0*scale),
        ImVec2::new(left+(64.0+width)*scale, top+40.0*scale),
        color(248,235,223,value as u8), 0.0);
}

#[cfg(all(ml_world_presentation, not(ml_switch_no_imgui)))]
mod mouth_flash {
    use core::sync::atomic::{AtomicU32, Ordering};
    use forge::imgui::{color::color, context, draw::DrawList};
    use forge::sys::imgui::ImVec2;

    static POSITION: AtomicU32 = AtomicU32::new(0);
    static RADII: AtomicU32 = AtomicU32::new(0);
    static PULSE: AtomicU32 = AtomicU32::new(0);

    #[unsafe(no_mangle)]
    extern "C" fn ml_publish_mouth(position: u32, radii: u32, pulse: u32) {
        POSITION.store(position, Ordering::Relaxed);
        RADII.store(radii, Ordering::Relaxed);
        PULSE.store(pulse, Ordering::Release);
    }

    pub fn draw() {
        let pulse = PULSE.swap(0, Ordering::AcqRel);
        if pulse == 0 { return; }
        let pos = POSITION.load(Ordering::Relaxed);
        let radii = RADII.load(Ordering::Relaxed);
        let size = context::get_io().DisplaySize;
        let x = (pos & 65535) as f32 * size.x / 65535.;
        let y = (pos >> 16) as f32 * size.y / 65535.;
        let w = (radii & 65535) as f32 * size.y / 65535.;
        let h = (radii >> 16) as f32 * size.y / 65535.;
        let blue = pulse & 256 != 0;
        let ray_bias = if blue { 0. } else { ((pulse >> 9) as f32 - 128.) / 127. };
        let strength = (pulse & 255) as f32 / 255.;
        let dl = DrawList::foreground();
        for i in (1..=12).rev() {
            let t = i as f32 / 12.;
            let inner = 1. - t;
            let r = if blue { (71. + 184.*inner) as u8 } else {255};
            let g = if blue { (157. + 98.*inner) as u8 } else {255};
            let ink = color(r,g,255,((12.+70.*inner)*strength) as u8);
            let outer_shift = w*t*t*ray_bias;
            for (rx,ry,shift) in [(w*t,h*t*0.25,outer_shift),(w*t*0.32,h*t,0.)] {
                dl.add_rect_filled(ImVec2::new(x-rx+shift,y-ry),ImVec2::new(x+rx+shift,y+ry),ink,rx.min(ry));
            }
        }
    }
}
#[cfg(all(ml_world_presentation, not(ml_switch_no_imgui)))]
mod stroke;
#[cfg(all(ml_world_presentation, not(ml_switch_no_imgui)))]
mod attack_flash;
#[cfg(all(ml_world_presentation, not(ml_switch_no_imgui)))]
mod iai_line {
    use core::sync::atomic::{AtomicU32, Ordering};
    use forge::imgui::{context, draw::DrawList};
    use forge::sys::imgui::ImVec2;
    static ARGS: [AtomicU32; 12] = [const { AtomicU32::new(0) }; 12];
    static RANK: AtomicU32 = AtomicU32::new(0);
    static STALE_MS: AtomicU32 = AtomicU32::new(0);
    #[unsafe(no_mangle)]
    unsafe extern "C" fn ml_iai_line(args: *const [f32; 12], rank: u32) {
        if rank != 0 {
            for (dst, v) in ARGS.iter().zip(unsafe { &*args }) {
                dst.store(v.to_bits(), Ordering::Relaxed);
            }
            STALE_MS.store(0, Ordering::Relaxed);
        }
        RANK.store(rank, Ordering::Release);
    }

    pub fn draw() {
        let cast = RANK.load(Ordering::Acquire);
        if cast == 0 { return; }
        let io = context::get_io();
        // A camera sample can be presented more than once between game updates.
        if STALE_MS.fetch_add((io.DeltaTime * 1000.).clamp(1., 100.) as u32, Ordering::Relaxed) >= 85 { return; }
        let rank = cast & 3;
        let [x0,y0,z0,x1,y1,z1,lo,hi,focal,age,origin,_] =
            core::array::from_fn(|i| f32::from_bits(ARGS[i].load(Ordering::Relaxed)));
        let size=io.DisplaySize;
        let stroke=super::stroke::Stroke{
            a:ImVec2::new(x0*size.x,y0*size.y),
            b:ImVec2::new(x1*size.x,y1*size.y),z0,z1,lo,hi,focal:focal*size.y,
        };
        stroke.draw(&DrawList::foreground(),age,rank,cast>>2,origin,0.,1.);
    }
}
