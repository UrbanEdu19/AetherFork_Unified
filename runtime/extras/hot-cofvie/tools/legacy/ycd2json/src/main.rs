//! ycd2json: a GTA V (or RDR2) clip dictionary (.ycd, as `openrage extract` writes it) as JSON keyframes.
//!
//! Decoding is OpenRAGE's (rage-formats `clip::parse_ycd`); this only writes what it reads:
//!   {"clips": [{"name", "sequential", "parts": [{"animation", "start", "end", "rate"}]}],
//!    "animations": [{"frames", "frames_per_block", "duration",
//!                    "tracks": [{"bone", "format", "track"}],     bone tag; format 0 vector, 1 quaternion;
//!                                                                track 0 translation, 1 rotation, 2 scale...
//!                    "values": [[[x, y, z, w] per frame] per track]}]}
//!
//! Usage: ycd2json <in.ycd> <out.json>

use std::fmt::Write as _;

use rage_formats::clip::parse_ycd;
use rage_resource::Resource;

fn num(out: &mut String, v: f32) {
    if v.is_finite() {
        let _ = write!(out, "{v}");
    } else {
        out.push('0');
    }
}

fn main() {
    let args: Vec<String> = std::env::args().collect();
    if args.len() != 3 {
        eprintln!("usage: ycd2json <in.ycd> <out.json>");
        std::process::exit(2);
    }
    let data = match std::fs::read(&args[1]) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("{}: {e}", args[1]);
            std::process::exit(1);
        }
    };
    let res = match Resource::from_rsc7(&data) {
        Ok(r) => r,
        Err(e) => {
            eprintln!("{}: not an RSC7 resource: {e}", args[1]);
            std::process::exit(1);
        }
    };
    let dict = match parse_ycd(&res) {
        Ok(d) => d,
        Err(e) => {
            eprintln!("{}: not a clip dictionary: {e}", args[1]);
            std::process::exit(1);
        }
    };
    let mut out = String::from("{\"clips\":[");
    for (i, c) in dict.clips.iter().enumerate() {
        if i > 0 {
            out.push(',');
        }
        let _ = write!(out, "{{\"name\":{:?},\"sequential\":{},\"parts\":[", c.name, c.sequential);
        for (j, p) in c.parts.iter().enumerate() {
            if j > 0 {
                out.push(',');
            }
            let _ = write!(out, "{{\"animation\":{},\"start\":", p.animation);
            num(&mut out, p.start);
            out.push_str(",\"end\":");
            num(&mut out, p.end);
            out.push_str(",\"rate\":");
            num(&mut out, p.rate);
            out.push('}');
        }
        out.push_str("]}");
    }
    out.push_str("],\"animations\":[");
    for (i, a) in dict.animations.iter().enumerate() {
        if i > 0 {
            out.push(',');
        }
        let _ = write!(out, "{{\"frames\":{},\"frames_per_block\":{},\"duration\":", a.frames, a.frames_per_block);
        num(&mut out, a.duration);
        out.push_str(",\"tracks\":[");
        for (t, tr) in a.tracks.iter().enumerate() {
            if t > 0 {
                out.push(',');
            }
            let _ = write!(out, "{{\"bone\":{},\"format\":{},\"track\":{}}}", tr.bone, tr.format, tr.track);
        }
        out.push_str("],\"values\":[");
        for t in 0..a.tracks.len() {
            if t > 0 {
                out.push(',');
            }
            out.push('[');
            for f in 0..a.frames {
                if f > 0 {
                    out.push(',');
                }
                let v = a.value(t, f as f32).unwrap_or([0.0, 0.0, 0.0, 1.0]);
                out.push('[');
                for (k, c) in v.iter().enumerate() {
                    if k > 0 {
                        out.push(',');
                    }
                    num(&mut out, *c);
                }
                out.push(']');
            }
            out.push(']');
        }
        out.push_str("]}");
    }
    out.push_str("]}\n");
    if let Err(e) = std::fs::write(&args[2], out) {
        eprintln!("{}: {e}", args[2]);
        std::process::exit(1);
    }
    eprintln!("{}: {} clips, {} animations", args[1], dict.clips.len(), dict.animations.len());
}
