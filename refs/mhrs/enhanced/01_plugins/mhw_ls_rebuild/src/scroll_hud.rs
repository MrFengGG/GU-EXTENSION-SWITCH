use core::sync::atomic::{AtomicU32, Ordering};
use forge::imgui::{context, draw::DrawList};
use forge::sys::imgui::ImVec2;

include!(concat!(env!("CARGO_MANIFEST_DIR"), "/../../.cache/rise_scroll_icons.rs"));

static VISIBLE_SCROLL: AtomicU32 = AtomicU32::new(0);
static SWITCH: AtomicU32 = AtomicU32::new(0);

#[unsafe(no_mangle)]
extern "C" fn ml_scroll_hint(scroll: u32) {
    SWITCH.store(scroll + 1, Ordering::Relaxed);
}

// Only publish a visible book when the native Spirit Gauge draws.
#[unsafe(no_mangle)]
extern "C" fn ml_scroll_on_hud(scroll: u32) {
    VISIBLE_SCROLL.store(scroll, Ordering::Relaxed);
}

#[forge::imgui_free_render]
fn draw_scroll_icon() {
    static PULSE_MS: AtomicU32 = AtomicU32::new(0);
    let scroll = VISIBLE_SCROLL.swap(0, Ordering::Relaxed);
    let update = SWITCH.swap(0, Ordering::Relaxed);
    let io = context::get_io();
    let remaining = match update {
        0 => PULSE_MS.load(Ordering::Relaxed),
        1 => 0,
        _ => 220,
    };
    PULSE_MS.store(remaining.saturating_sub((io.DeltaTime * 1000.0) as u32), Ordering::Relaxed);
    let rects = match scroll {
        1 => RED,
        2 => BLUE,
        _ => return,
    };
    let size = io.DisplaySize;
    let scale = size.y / 720.0 * (1.0 + remaining as f32 / 1100.0);
    let x = (size.x - SPRITE_SIZE * scale) * 0.5;
    let y = size.y * 0.86 - SPRITE_SIZE * scale * 0.5;
    let point = |px: u8, py: u8| ImVec2::new(x + px as f32 * scale, y + py as f32 * scale);
    let draw = DrawList::foreground();
    for &(left, top, right, bottom, color) in rects {
        draw.add_rect_filled(point(left, top), point(right, bottom), color, 0.0);
    }
}
