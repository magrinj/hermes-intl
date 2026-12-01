//! C ABI mirrored by cpp/hermes_intl_core.h. Every `unsafe extern` fn requires pointers valid for
//! their lengths (or null with length 0) and handles from the matching `*_new`, freed once.
#![allow(clippy::missing_safety_doc)]

pub mod displaynames;
pub mod duration;
#[rustfmt::skip]
mod displaynames_data;
pub mod list;
pub mod locale;
pub mod number;
#[rustfmt::skip]
mod number_data;
pub mod parts;
pub mod plural;
pub mod relativetime;
pub mod segmenter;

use core::ffi::c_char;
use displaynames::DisplayNames;
use duration::DurationFormat;
use icu::list::ListFormatter;
use plural::{Options, Rules};
use relativetime::RelativeTimeFormat;
use segmenter::Segmenter;

unsafe fn str<'a>(p: *const c_char, len: usize) -> &'a str {
    if p.is_null() {
        return "";
    }
    core::str::from_utf8(core::slice::from_raw_parts(p as *const u8, len)).unwrap_or("")
}

/// Canonical form of a language tag; null if it is not well-formed.
#[no_mangle]
pub unsafe extern "C" fn hi_canonicalize(tag: *const c_char, len: usize) -> HiStr {
    owned(locale::canonicalize(str(tag, len)))
}

/// Best available locale for a canonical tag; null if none.
#[no_mangle]
pub unsafe extern "C" fn hi_lookup(tag: *const c_char, len: usize) -> HiStr {
    owned(locale::lookup(str(tag, len)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_default_locale(host: *const c_char, len: usize) -> HiStr {
    owned(Some(locale::default_locale(str(host, len))))
}

/// A JS numeric argument: `s` (UTF-8 decimal literal, `len` bytes) when non-null, else `f`.
#[repr(C)]
pub struct HiNumber {
    pub f: f64,
    pub s: *const c_char,
    pub len: usize,
}

unsafe fn decimal(n: &HiNumber) -> Option<fixed_decimal::Decimal> {
    if n.s.is_null() {
        plural::from_f64(n.f)
    } else {
        plural::from_str(str(n.s, n.len))
    }
}

/// Null if the locale has no data.
#[no_mangle]
pub unsafe extern "C" fn hi_pr_new(
    locale: *const c_char,
    len: usize,
    o: *const Options,
) -> *mut Rules {
    Rules::new(str(locale, len), *o).map_or(core::ptr::null_mut(), |r| Box::into_raw(Box::new(r)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_pr_free(r: *mut Rules) {
    if !r.is_null() {
        drop(Box::from_raw(r));
    }
}

/// Bitmask over zero, one, two, few, many, other.
#[no_mangle]
pub unsafe extern "C" fn hi_pr_categories(r: *const Rules) -> u8 {
    (*r).categories()
}

fn index(c: icu::plurals::PluralCategory) -> u8 {
    plural::ALL.iter().position(|a| *a == c).unwrap_or(5) as u8
}

/// Category index (0 zero … 5 other).
#[no_mangle]
pub unsafe extern "C" fn hi_pr_select(r: *const Rules, x: *const HiNumber) -> u8 {
    index((*r).select(decimal(&*x)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_pr_select_range(
    r: *const Rules,
    x: *const HiNumber,
    y: *const HiNumber,
) -> u8 {
    index((*r).select_range(decimal(&*x), decimal(&*y)))
}

/// A Rust-owned UTF-8 string; `ptr` null = no result. Free with `hi_str_free`.
#[repr(C)]
pub struct HiStr {
    pub ptr: *mut c_char,
    pub len: usize,
}

fn owned(s: Option<String>) -> HiStr {
    match s {
        Some(s) => {
            let b = s.into_bytes().into_boxed_slice();
            let len = b.len();
            HiStr {
                ptr: Box::into_raw(b) as *mut c_char,
                len,
            }
        }
        None => HiStr {
            ptr: core::ptr::null_mut(),
            len: 0,
        },
    }
}

#[no_mangle]
pub unsafe extern "C" fn hi_str_free(s: HiStr) {
    if !s.ptr.is_null() {
        drop(Box::from_raw(core::ptr::slice_from_raw_parts_mut(
            s.ptr as *mut u8,
            s.len,
        )));
    }
}

#[no_mangle]
pub unsafe extern "C" fn hi_locale_maximize(tag: *const c_char, len: usize) -> HiStr {
    owned(locale::maximize(str(tag, len)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_locale_minimize(tag: *const c_char, len: usize) -> HiStr {
    owned(locale::minimize(str(tag, len)))
}

/// 0 ltr, 1 rtl, 2 unknown.
#[no_mangle]
pub unsafe extern "C" fn hi_locale_direction(tag: *const c_char, len: usize) -> u8 {
    locale::direction(str(tag, len))
}

/// First day (1 Mon ..= 7 Sun) in the low byte, weekend day d at bit 7 + d.
#[no_mangle]
pub unsafe extern "C" fn hi_locale_week_info(tag: *const c_char, len: usize) -> u16 {
    locale::week_info(str(tag, len))
}

#[no_mangle]
pub unsafe extern "C" fn hi_locale_numbering_system(tag: *const c_char, len: usize) -> HiStr {
    owned(Some(locale::default_numbering_system(str(tag, len))))
}

#[no_mangle]
pub unsafe extern "C" fn hi_numbering_system_supported(nu: *const c_char, len: usize) -> bool {
    locale::numbering_system_supported(str(nu, len))
}

/// Space-separated canonical IANA ids for a region.
#[no_mangle]
pub unsafe extern "C" fn hi_region_time_zones(region: *const c_char, len: usize) -> HiStr {
    owned(Some(locale::time_zones(str(region, len))))
}

/// Space-separated, sorted.
#[no_mangle]
pub extern "C" fn hi_time_zones() -> HiStr {
    owned(Some(locale::all_time_zones()))
}

/// Space-separated, sorted.
#[no_mangle]
pub extern "C" fn hi_numbering_systems() -> HiStr {
    owned(Some(number::numbering_systems()))
}

/// `style`: 0 long, 1 short, 2 narrow. Null if the locale does not parse.
#[no_mangle]
pub unsafe extern "C" fn hi_rtf_new(
    locale: *const c_char,
    len: usize,
    style: u8,
    auto: bool,
) -> *mut RelativeTimeFormat {
    RelativeTimeFormat::new(str(locale, len), style, auto)
        .map_or(core::ptr::null_mut(), |f| Box::into_raw(Box::new(f)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_rtf_free(f: *mut RelativeTimeFormat) {
    if !f.is_null() {
        drop(Box::from_raw(f));
    }
}

/// `unit` 0 second ..= 7 year; `value` finite. `packed` = formatToParts encoding (parts.rs).
#[no_mangle]
pub unsafe extern "C" fn hi_rtf_format(
    f: *const RelativeTimeFormat,
    value: f64,
    unit: u8,
    packed: bool,
) -> HiStr {
    let f = &*f;
    owned(if packed {
        f.segments(value, unit).map(|s| parts::pack(&s))
    } else {
        f.format(value, unit)
    })
}

#[cfg(any(target_vendor = "apple", target_os = "android"))]
unsafe fn value(n: &HiNumber) -> number::Value {
    match decimal(n) {
        Some(d) => number::Value::Finite(d),
        None if n.f.is_nan() => number::Value::NaN,
        None => number::Value::Infinity(n.f < 0.0),
    }
}

// Intl.NumberFormat host functions for Apple and Android (js/bootstrap.js).

/// ISO 4217 minor unit digits; 2 for an unknown code.
#[cfg(any(target_vendor = "apple", target_os = "android"))]
#[no_mangle]
pub unsafe extern "C" fn hi_currency_digits(code: *const c_char, len: usize) -> u8 {
    number::currency_digits(str(code, len))
}

/// `unit`: a sanctioned unit or two joined by "-per-" (style unit). Null if the locale has no data.
#[cfg(any(target_vendor = "apple", target_os = "android"))]
#[no_mangle]
pub unsafe extern "C" fn hi_nf_new(
    locale: *const c_char,
    len: usize,
    o: *const number::NumberOptions,
    unit: *const c_char,
    unit_len: usize,
) -> *mut number::NumberFormat {
    number::NumberFormat::new(str(locale, len), *o, str(unit, unit_len))
        .map_or(core::ptr::null_mut(), |f| Box::into_raw(Box::new(f)))
}

#[cfg(any(target_vendor = "apple", target_os = "android"))]
#[no_mangle]
pub unsafe extern "C" fn hi_nf_free(f: *mut number::NumberFormat) {
    if !f.is_null() {
        drop(Box::from_raw(f));
    }
}

/// `packed` = formatToParts encoding (parts.rs).
#[cfg(any(target_vendor = "apple", target_os = "android"))]
#[no_mangle]
pub unsafe extern "C" fn hi_nf_format(
    f: *const number::NumberFormat,
    x: *const HiNumber,
    packed: bool,
) -> HiStr {
    owned((*f).format(&value(&*x)).map(|s| join(s, packed)))
}

/// `x` and `y` not NaN. `packed` = formatRangeToParts encoding, sources in bits 5 and 6.
#[cfg(any(target_vendor = "apple", target_os = "android"))]
#[no_mangle]
pub unsafe extern "C" fn hi_nf_format_range(
    f: *const number::NumberFormat,
    x: *const HiNumber,
    y: *const HiNumber,
    packed: bool,
) -> HiStr {
    owned(
        (*f).format_range(&value(&*x), &value(&*y))
            .map(|s| join(s, packed)),
    )
}

#[cfg(any(target_vendor = "apple", target_os = "android"))]
fn join(segs: Vec<parts::Seg>, packed: bool) -> String {
    if packed {
        parts::pack(&segs)
    } else {
        segs.into_iter().map(|s| s.1).collect()
    }
}

/// `kind`: 0 language, 1 region, 2 script, 3 currency, 4 calendar, 5 dateTimeField; `style`: 0 long,
/// 1 short, 2 narrow; `dialect` for languages. Null if the locale has no data.
#[no_mangle]
pub unsafe extern "C" fn hi_dn_new(
    locale: *const c_char,
    len: usize,
    kind: u8,
    style: u8,
    dialect: bool,
) -> *mut DisplayNames {
    DisplayNames::new(str(locale, len), kind, style, dialect)
        .map_or(core::ptr::null_mut(), |d| Box::into_raw(Box::new(d)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_dn_free(d: *mut DisplayNames) {
    if !d.is_null() {
        drop(Box::from_raw(d));
    }
}

/// The name for a canonical code; null if there is none.
#[no_mangle]
pub unsafe extern "C" fn hi_dn_of(
    d: *const DisplayNames,
    code: *const c_char,
    len: usize,
) -> HiStr {
    owned((*d).of(str(code, len)))
}

/// [[TwoDigitHours]] of a locale's digital duration format.
#[no_mangle]
pub unsafe extern "C" fn hi_df_two_digit_hours(locale: *const c_char, len: usize) -> bool {
    duration::two_digit_hours(str(locale, len))
}

/// `base`: 0 long, 1 short, 2 narrow, 3 digital; `styles`: 10 unit styles, years to nanoseconds
/// (duration.rs); bit i of `always`: unit i's display is "always"; `fractional_digits` < 0 for
/// undefined. Null if the locale has no data.
#[no_mangle]
pub unsafe extern "C" fn hi_df_new(
    locale: *const c_char,
    len: usize,
    base: u8,
    styles: *const u8,
    always: u16,
    fractional_digits: i8,
) -> *mut DurationFormat {
    let styles: [u8; 10] = core::slice::from_raw_parts(styles, 10)
        .try_into()
        .unwrap_or([0; 10]);
    let fd = u8::try_from(fractional_digits).ok();
    DurationFormat::new(str(locale, len), base, styles, always, fd)
        .map_or(core::ptr::null_mut(), |f| Box::into_raw(Box::new(f)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_df_free(f: *mut DurationFormat) {
    if !f.is_null() {
        drop(Box::from_raw(f));
    }
}

/// IsValidDuration over the 10 fields, years to nanoseconds.
#[no_mangle]
pub unsafe extern "C" fn hi_duration_valid(fields: *const f64) -> bool {
    duration::is_valid(
        core::slice::from_raw_parts(fields, 10)
            .try_into()
            .unwrap_or([f64::NAN; 10]),
    )
}

/// `fields`: a valid duration, years to nanoseconds. `packed` = formatToParts encoding (parts.rs),
/// each kind carrying its unit (1 years ..= 10 nanoseconds) in bits 7 and up.
#[no_mangle]
pub unsafe extern "C" fn hi_df_format(
    f: *const DurationFormat,
    fields: *const f64,
    packed: bool,
) -> HiStr {
    let fields: [f64; 10] = core::slice::from_raw_parts(fields, 10)
        .try_into()
        .unwrap_or([0.0; 10]);
    owned((*f).segments(fields).map(|s| {
        if packed {
            parts::pack(&s)
        } else {
            s.into_iter().map(|s| s.1).collect()
        }
    }))
}

/// `kind`: 0 conjunction, 1 disjunction, 2 unit; `style`: 0 long, 1 short, 2 narrow.
#[no_mangle]
pub unsafe extern "C" fn hi_lf_new(
    locale: *const c_char,
    len: usize,
    kind: u8,
    style: u8,
) -> *mut ListFormatter {
    list::new(str(locale, len), kind, style)
        .map_or(core::ptr::null_mut(), |f| Box::into_raw(Box::new(f)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_lf_free(f: *mut ListFormatter) {
    if !f.is_null() {
        drop(Box::from_raw(f));
    }
}

#[repr(C)]
pub struct HiSlice {
    pub ptr: *const c_char,
    pub len: usize,
}

#[no_mangle]
pub unsafe extern "C" fn hi_lf_format(
    f: *const ListFormatter,
    items: *const HiSlice,
    n: usize,
    packed: bool,
) -> HiStr {
    // An empty C++ vector may hand over a null pointer; from_raw_parts needs non-null even for 0.
    let items: Vec<&str> = if n == 0 {
        Vec::new()
    } else {
        core::slice::from_raw_parts(items, n)
            .iter()
            .map(|s| str(s.ptr, s.len))
            .collect()
    };
    let f = &*f;
    owned(Some(if packed {
        parts::pack(&list::segments(f, &items))
    } else {
        f.format_to_string(items.iter())
    }))
}

/// `granularity`: 0 grapheme, 1 word, 2 sentence. Null if the locale does not parse.
#[no_mangle]
pub unsafe extern "C" fn hi_seg_new(
    locale: *const c_char,
    len: usize,
    granularity: u8,
) -> *mut Segmenter {
    Segmenter::new(str(locale, len), granularity)
        .map_or(core::ptr::null_mut(), |s| Box::into_raw(Box::new(s)))
}

#[no_mangle]
pub unsafe extern "C" fn hi_seg_free(s: *mut Segmenter) {
    if !s.is_null() {
        drop(Box::from_raw(s));
    }
}

/// A Rust-owned u32 array. Free with `hi_u32s_free`.
#[repr(C)]
pub struct HiU32s {
    pub ptr: *mut u32,
    pub len: usize,
}

/// The segment ends of `text` (UTF-16, `n` units), packed by `segmenter::pack`.
#[no_mangle]
pub unsafe extern "C" fn hi_seg_breaks(s: *const Segmenter, text: *const u16, n: usize) -> HiU32s {
    let text = if n == 0 {
        &[]
    } else {
        core::slice::from_raw_parts(text, n)
    };
    let b = segmenter::pack(&(*s).breaks(text)).into_boxed_slice();
    let len = b.len();
    HiU32s {
        ptr: Box::into_raw(b) as *mut u32,
        len,
    }
}

#[no_mangle]
pub unsafe extern "C" fn hi_u32s_free(a: HiU32s) {
    drop(Box::from_raw(core::ptr::slice_from_raw_parts_mut(
        a.ptr, a.len,
    )));
}
