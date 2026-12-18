use core::sync::atomic::{AtomicU32, Ordering};
static VISIBLE_SCROLL: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
extern "C" fn ml_scroll_hint(scroll: u32) {
    unsafe extern "C" { fn ml_ls_scroll_animation(page: u32); }
    unsafe { ml_ls_scroll_animation(scroll); }
}

// Only publish a visible book when the native Spirit Gauge draws.
#[unsafe(no_mangle)]
extern "C" fn ml_scroll_on_hud(scroll: u32, _wire: u32) {
    VISIBLE_SCROLL.store(scroll, Ordering::Relaxed);
}

#[forge::imgui_free_render]
fn draw_rise_overlay() {
    let scroll = VISIBLE_SCROLL.swap(0, Ordering::Relaxed);
    unsafe extern "C" { fn ml_ls_draw_overlay(visible: u32); }
    unsafe { ml_ls_draw_overlay(scroll); }
}

#[forge::imgui_render]
fn draw_hud_settings() {
    unsafe extern "C" { fn ml_ls_hud_settings(); }
    unsafe { ml_ls_hud_settings(); }
}
