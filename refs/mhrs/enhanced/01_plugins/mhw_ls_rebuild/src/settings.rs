use alloc::string::String;
use core::{fmt::Write, sync::atomic::{AtomicBool, AtomicU32, Ordering}};

#[path = "../../../shared/native_prefs.rs"]
mod native_prefs;
#[path = "../../../shared/native_settings.rs"]
mod native_settings;
use native_settings::{Setting, BOOL, CAPTION, COUNT, DESCRIBE, READ, WRITE};

const FILE: &str = "gu_world_style_settings.ini";
// Order is shared with the native equipment-box page.
const KEYS: [&str; 9] = [
    "iai_rank_up", "red_dividing_slash", "blue_dividing_slash",
    "red_double_draw", "blue_double_draw", "spirit_two_swap_ry", "foresight_swap_ry",
    "red_sacred_sheathe", "blue_sacred_sheathe",
];
const DEFAULT: u32 = (1 << 0) | (1 << 1) | (1 << 4) | (1 << 8);
static VALUES: AtomicU32 = AtomicU32::new(DEFAULT);
static READY: AtomicBool = AtomicBool::new(false);
static ITEMS: [Setting; KEYS.len()] = [
    Setting::new(c"大居合反击命中升刃", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 一文字斩和无双", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 一文字斩和无双", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 移动拔刀二连斩", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 移动拔刀二连斩", c"", 0, 1, 1, BOOL),
    Setting::new(c"气刃斩Ⅱ后 R与Y 对调", c"", 0, 1, 1, BOOL),
    Setting::new(c"看破成功后 R与Y 对调", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 R与B 神威居合", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 R与B 神威居合", c"", 0, 1, 1, BOOL),
];

pub fn initialize() {
    let mut data = [0; 512];
    let mut values = DEFAULT;
    if let Some(length) = native_prefs::read(FILE, &mut data) {
        if let Ok(text) = core::str::from_utf8(&data[..length]) {
            for line in text.lines() {
                if let Some((key, value)) = line.split_once('=') {
                    if let Some(index) = KEYS.iter().position(|name| *name == key.trim()) {
                        let mask = 1 << index;
                        match value.trim() {
                            "0" => values &= !mask,
                            "1" => values |= mask,
                            _ => {}
                        }
                    }
                }
            }
        }
    }
    VALUES.store(values, Ordering::Relaxed);
    READY.store(true, Ordering::Release);
}

#[unsafe(no_mangle)]
pub extern "C" fn ml_world_setting_changes() -> u32 {
    VALUES.load(Ordering::Relaxed) ^ DEFAULT
}

fn set_value(index: usize, value: u32) -> bool {
    let mask = 1 << index;
    let old = VALUES.load(Ordering::Relaxed);
    let next = (old & !mask) | (value << index);
    if next == old {
        return true;
    }
    let mut data = String::new();
    for (index, key) in KEYS.iter().enumerate() {
        let _ = writeln!(data, "{key} = {}", (next >> index) & 1);
    }
    if !native_prefs::write(FILE, &data) {
        return false;
    }
    VALUES.store(next, Ordering::Relaxed);
    true
}

#[unsafe(no_mangle)]
pub extern "C" fn gu_native_mod_settings_v1(command: u32, index: u32, value: i32) -> u32 {
    if !READY.load(Ordering::Acquire) {
        return 0;
    }
    let i = index as usize;
    match command {
        COUNT => ITEMS.len() as u32,
        CAPTION => c"世界风格太刀".as_ptr() as u32,
        DESCRIBE if i < ITEMS.len() => &ITEMS[i] as *const Setting as u32,
        READ if i < ITEMS.len() => (VALUES.load(Ordering::Relaxed) >> index) & 1,
        WRITE if i < ITEMS.len() && (0..=1).contains(&value) => u32::from(set_value(i, value as u32)),
        _ => 0,
    }
}

const ART_FILES: [[&str; 2]; 3] = [
    ["gu_world_arts_1_red.ini", "gu_world_arts_1_blue.ini"],
    ["gu_world_arts_2_red.ini", "gu_world_arts_2_blue.ini"],
    ["gu_world_arts_3_red.ini", "gu_world_arts_3_blue.ini"],
];

#[unsafe(no_mangle)]
pub extern "C" fn ml_world_art_book(slot: usize, book: usize) -> u32 {
    let Some(name) = ART_FILES.get(slot).and_then(|pair| pair.get(book)) else { return 0 };
    let mut data = [0; 32];
    let Some(len) = native_prefs::read(name, &mut data) else { return 0 };
    core::str::from_utf8(&data[..len]).ok().and_then(|s| s.trim().parse().ok()).unwrap_or(0)
}

#[unsafe(no_mangle)]
pub extern "C" fn ml_world_art_save(slot: usize, book: usize, value: u32) -> bool {
    let Some(name) = ART_FILES.get(slot).and_then(|pair| pair.get(book)) else { return false };
    native_prefs::write(name, &alloc::format!("{value}\n"))
}
