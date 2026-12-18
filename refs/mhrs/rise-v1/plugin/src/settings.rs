use alloc::string::String;
use core::{fmt::Write, sync::atomic::{AtomicBool, AtomicU32, Ordering}};

#[path = "../../shared/native_prefs.rs"]
mod native_prefs;
#[path = "../../shared/native_settings.rs"]
mod native_settings;
use native_settings::{Setting, BOOL, CAPTION, COUNT, DESCRIBE, READ, WRITE};

const FILE: &str = "gu_world_style_settings.ini";
// Order is shared with the native equipment-box page.
const KEYS: [&str; 18] = [
    "red_dividing_slash", "blue_dividing_slash",
    "red_double_draw", "blue_double_draw",
    "red_sacred_sheathe", "blue_sacred_sheathe",
    "red_silk_x", "blue_silk_x", "red_silk_a", "blue_silk_a",
    "sacred_quick_sheathe_level", "special_quick_sheathe_level",
    "split_dash_weapon", "sacred_evade_extender", "wirebug_whisperer", "world_iai", "impact_shake", "body_light",
];
const SACRED_LEVEL: usize = 10;
const SHEATHE_DEFAULT: u32 = (3 << 17) | (3 << 19);
const LEGACY_MASK: u32 = SHEATHE_DEFAULT | (1 << 0) | (1 << 1) | (1 << 4) | (1 << 8) | (1 << 11) | (1 << 14);
const DEFAULT: u32 = (2 << 27) | (2 << 29) | SHEATHE_DEFAULT | (1 << 0) | (1 << 2) | (1 << 4) | (1 << 8) | (2 << 9) | (1 << 11) | (1 << 14);
const SHIFTS: [u32; KEYS.len()] = [1, 2, 3, 4, 7, 8, 9, 11, 13, 14, 17, 19, 21, 22, 24, 26, 27, 29];
fn value_mask(index: usize) -> u32 {
    if ITEMS[index].max > 1 { 3 } else { 1 }
}
fn value_at(values: u32, i: usize) -> u32 {
    (values >> SHIFTS[i]) & value_mask(i)
}
fn replace_value(values: u32, i: usize, value: u32) -> u32 {
    (values & !(value_mask(i) << SHIFTS[i])) | (value << SHIFTS[i])
}
static VALUES: AtomicU32 = AtomicU32::new(DEFAULT);
static READY: AtomicBool = AtomicBool::new(false);
static ITEMS: [Setting; KEYS.len()] = [
    Setting::new(c"红书 一文字斩和无双", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 一文字斩和无双", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 移动拔刀二连斩", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 移动拔刀二连斩", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 神威居合", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 神威居合", c"", 0, 1, 1, BOOL),
    Setting::new(c"红书 ZL+X 刚气刃/樱花/飞翔踢", c"", 0, 2, 1, 0),
    Setting::new(c"蓝书 ZL+X 刚气刃/樱花/飞翔踢", c"", 0, 2, 1, 0),
    Setting::new(c"红书 ZL+A 圆月（关为水月）", c"", 0, 1, 1, BOOL),
    Setting::new(c"蓝书 ZL+A 圆月（关为水月）", c"", 0, 1, 1, BOOL),
    Setting::new(c"神威居合纳刀术", c"朱苍两书共用，影响神威居合的纳刀与蓄力起手。", 0, 3, 1, 0),
    Setting::new(c"特殊纳刀纳刀术", c"朱苍两书共用，影响特殊纳刀的入鞘动作。", 0, 3, 1, 0),
    Setting::new(c"分开冲刺与气刃键", c"关闭为原生模式。开启为分离模式，R 收刀及冲刺，ZR 执行气刃动作。", 0, 1, 1, BOOL),
    Setting::new(c"神威蓄力回避距离", c"只影响神威居合蓄力期间的四向垫步。", 0, 3, 1, 0),
    Setting::new(c"翔虫使", c"Lv2 加快受身冷却，Lv3 另加快地面恢复。当前翔虫均为常驻。", 0, 3, 1, 0),
    Setting::new(c"大居合机制", c"关闭为崛起。开启后反击增伤保刃，失败降一刃。", 0, 1, 1, BOOL),
    Setting::new(c"命中震屏", c"关闭、弱、标准、强。只调整太刀招式和命中的震屏。", 0, 3, 1, 0),
    Setting::new(c"身体特效亮度", c"低、适中、标准、强。调整气焰、聚气和身体弧光。", 0, 3, 1, 0),
];
static ITEMS_EN: [Setting; KEYS.len()] = [
    Setting::new(c"Red Scroll - Spirit Reckoning Combo", c"", 0, 1, 1, BOOL),
    Setting::new(c"Blue Scroll - Spirit Reckoning Combo", c"", 0, 1, 1, BOOL),
    Setting::new(c"Red Scroll - Drawn Double Slash", c"", 0, 1, 1, BOOL),
    Setting::new(c"Blue Scroll - Drawn Double Slash", c"", 0, 1, 1, BOOL),
    Setting::new(c"Red Scroll - Sacred Sheathe", c"", 0, 1, 1, BOOL),
    Setting::new(c"Blue Scroll - Sacred Sheathe", c"", 0, 1, 1, BOOL),
    Setting::new(c"Red Scroll - ZL+X: Tempered / Sakura / Kick", c"", 0, 2, 1, 0),
    Setting::new(c"Blue Scroll - ZL+X: Tempered / Sakura / Kick", c"", 0, 2, 1, 0),
    Setting::new(c"Red Scroll - ZL+A: Harvest Moon (off: Serene Pose)", c"", 0, 1, 1, BOOL),
    Setting::new(c"Blue Scroll - ZL+A: Harvest Moon (off: Serene Pose)", c"", 0, 1, 1, BOOL),
    Setting::new(c"Sacred Sheathe: Quick Sheathe", c"Adjusts Sacred Sheathe entry and charge startup on both scrolls.", 0, 3, 1, 0),
    Setting::new(c"Special Sheathe: Quick Sheathe", c"Adjusts Special Sheathe entry on both scrolls.", 0, 3, 1, 0),
    Setting::new(c"Separate Dash and Spirit", c"Off uses native controls. On assigns dash and sheathe to R and Spirit attacks to ZR.", 0, 1, 1, BOOL),
    Setting::new(c"Sacred Sheathe Evade", c"Sets step distance while charging Sacred Sheathe.", 0, 3, 1, 0),
    Setting::new(c"Wirebug Whisperer", c"Lv2 speeds up Wirefall recovery. Lv3 also speeds up ground recovery. Wirebugs are permanent.", 0, 3, 1, 0),
    Setting::new(c"Iai Spirit Slash", c"Off: Rise. On: stronger World counters, lose one level on failure.", 0, 1, 1, BOOL),
    Setting::new(c"Impact Shake", c"Off, Light, Normal, Strong. Long Sword actions and hits.", 0, 3, 1, 0),
    Setting::new(c"Body FX Brightness", c"Low, Medium, Normal, Strong. Aura and charge effects.", 0, 3, 1, 0),
];

unsafe extern "C" { fn ml_ls_use_english() -> u32; }

fn parse_values(text: &str) -> u32 {
    let mut values = DEFAULT;
    let mut sacred_level_set = false;
    let mut legacy_sacred_level = None;
    for line in text.lines() {
        let Some((key, value)) = line.split_once('=') else { continue };
        let Ok(value) = value.trim().parse::<u32>() else { continue };
        let key = key.trim();
        if let Some(index) = KEYS.iter().position(|name| *name == key) {
            if value <= ITEMS[index].max as u32 {
                values = replace_value(values, index, value);
                sacred_level_set |= index == SACRED_LEVEL;
            }
        } else if key == "sacred_quick_sheathe3" && value <= 1 {
            legacy_sacred_level = Some(3 * value);
        }
    }
    if let Some(value) = legacy_sacred_level.filter(|_| !sacred_level_set) {
        values = replace_value(values, SACRED_LEVEL, value);
    }
    values
}

pub fn initialize() {
    let mut data = [0; 512];
    let mut values = DEFAULT;
    if let Some(length) = native_prefs::read(FILE, &mut data) {
        if let Ok(text) = core::str::from_utf8(&data[..length]) {
            values = parse_values(text);
        }
    }
    VALUES.store(values, Ordering::Relaxed);
    READY.store(true, Ordering::Release);
}

#[unsafe(no_mangle)]
pub extern "C" fn ml_world_setting_changes() -> u32 {
    VALUES.load(Ordering::Relaxed) ^ LEGACY_MASK
}

fn set_value(index: usize, value: u32) -> bool {
    let old = VALUES.load(Ordering::Relaxed);
    let next = replace_value(old, index, value);
    if next == old {
        return true;
    }
    let mut data = String::new();
    for (index, key) in KEYS.iter().enumerate() {
        let _ = writeln!(data, "{key} = {}", value_at(next, index));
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
        CAPTION => if unsafe { ml_ls_use_english() } != 0 { c"Rise Style Long Sword".as_ptr() as u32 } else { c"崛起风格太刀".as_ptr() as u32 },
        DESCRIBE if i < ITEMS.len() => { let items = if unsafe { ml_ls_use_english() } != 0 { &ITEMS_EN } else { &ITEMS }; &items[i] as *const Setting as u32 },
        READ if i < ITEMS.len() => value_at(VALUES.load(Ordering::Relaxed), i),
        WRITE if i < ITEMS.len() && (0..=ITEMS[i].max).contains(&value) => u32::from(set_value(i, value as u32)),
        _ => 0,
    }
}
