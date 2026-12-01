//! Experimental ICU4X date-only range formatter. Run via bench/datetime-range.mjs.
use icu::calendar::{cal::Gregorian, Date};
use icu::datetime::{fieldsets::YMD, range::DateRangeFormatter};
use icu::locale::Locale;
use std::{
    hint::black_box,
    io::{self, BufRead},
    time::Instant,
};
use writeable::Writeable;

fn date(value: &str) -> Date<Gregorian> {
    let [y, m, d]: [&str; 3] = value.split('-').collect::<Vec<_>>().try_into().unwrap();
    Date::try_new_gregorian(y.parse().unwrap(), m.parse().unwrap(), d.parse().unwrap()).unwrap()
}

fn formatter(locale: &Locale) -> DateRangeFormatter<YMD> {
    DateRangeFormatter::try_new(locale.clone().into(), YMD::medium()).unwrap()
}

fn measure(mut op: impl FnMut(), count: u32) -> Vec<f64> {
    for _ in 0..(count / 5) {
        op();
    }
    (0..7)
        .map(|_| {
            let started = Instant::now();
            for _ in 0..count {
                op();
            }
            started.elapsed().as_secs_f64() * 1e6 / f64::from(count)
        })
        .collect()
}

fn main() {
    for line in io::stdin().lock().lines() {
        let line = line.unwrap();
        let [locale, start, end]: [&str; 3] =
            line.split('\t').collect::<Vec<_>>().try_into().unwrap();
        let locale = locale.parse().unwrap();
        let (start, end) = (date(start), date(end));
        println!(
            "{}",
            formatter(&locale).format(&start, &end).write_to_string()
        );
    }

    let locale = "en-US".parse().unwrap();
    let (start, end) = (date("2026-11-02"), date("2026-11-07"));
    let fmt = formatter(&locale);
    let reuse = measure(
        || {
            black_box(
                fmt.format(black_box(&start), black_box(&end))
                    .write_to_string()
                    .into_owned(),
            );
        },
        50_000,
    );
    let construct = measure(
        || {
            black_box(
                formatter(black_box(&locale))
                    .format(&start, &end)
                    .write_to_string()
                    .into_owned(),
            );
        },
        3_000,
    );
    println!("{{\"reuse\":{reuse:?},\"construct\":{construct:?}}}");
}
