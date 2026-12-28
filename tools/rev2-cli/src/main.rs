//! rev2-cli: offline verification, INI validation, and read-only ARC v7 scanner.
//! Author: ThyagoToledo

mod arc;
mod ini;
mod sha256;

use std::env;
use std::path::Path;
use std::process::ExitCode;

const EXPECTED_REREV2_SHA256: &str =
    "55AC7D2BD80704C6A8A1FA7BD2371726ADBAA01AE0FDA056198FB042404367F9";

fn print_help() {
    println!("rev2-cli 0.1.0 - offline helper for Rev2CoopPlus");
    println!("Usage:");
    println!("  rev2-cli verify <game_dir>");
    println!("  rev2-cli ini status <path>");
    println!("  rev2-cli ini get <path> <key>");
    println!("  rev2-cli ini set <path> <key> <val>");
    println!("  rev2-cli arc-scan <file_or_dir>");
    println!("  rev2-cli --help");
}

fn cmd_verify(game_dir: &Path) -> Result<(), String> {
    if !game_dir.is_dir() {
        return Err(format!("game directory not found: {}", game_dir.display()));
    }

    let exe_path = game_dir.join("rerev2.exe");
    let (exe_digest, exe_size) = sha256::sha256_file(&exe_path)
        .map_err(|e| format!("missing/unreadable rerev2.exe ({}): {e}", exe_path.display()))?;
    let exe_hex = sha256::to_hex_upper(&exe_digest);
    let exe_ok = exe_hex == EXPECTED_REREV2_SHA256;
    println!(
        "rerev2.exe: size={exe_size} sha256={exe_hex} status={}",
        if exe_ok { "OK" } else { "MISMATCH" }
    );

    let steam_path = game_dir.join("steam_api.dll");
    let (steam_digest, steam_size) = sha256::sha256_file(&steam_path)
        .map_err(|e| format!("missing/unreadable steam_api.dll ({}): {e}", steam_path.display()))?;
    let steam_hex = sha256::to_hex_upper(&steam_digest);
    println!("steam_api.dll: size={steam_size} sha256={steam_hex} status=OK");

    let dinput_path = game_dir.join("dinput8.dll");
    if dinput_path.exists() {
        let (din_digest, din_size) = sha256::sha256_file(&dinput_path)
            .map_err(|e| format!("unreadable dinput8.dll ({}): {e}", dinput_path.display()))?;
        println!(
            "dinput8.dll: size={din_size} sha256={} status=PRESENT",
            sha256::to_hex_upper(&din_digest)
        );
    } else {
        println!("dinput8.dll: status=ABSENT (optional)");
    }

    if !exe_ok {
        return Err(format!(
            "rerev2.exe SHA-256 mismatch: expected {EXPECTED_REREV2_SHA256}, got {exe_hex}"
        ));
    }
    Ok(())
}

fn cmd_ini(args: &[String]) -> Result<(), String> {
    let Some(action) = args.first().map(String::as_str) else {
        return Err("missing ini action (status|get|set)".to_string());
    };
    match action {
        "status" => {
            if args.len() != 2 {
                return Err("usage: rev2-cli ini status <path>".to_string());
            }
            let path = Path::new(&args[1]);
            let doc = ini::IniDoc::load(path).map_err(|e| e.to_string())?;
            println!("file={}", path.display());
            for spec in ini::KNOWN_KEYS {
                match doc.get(spec.name) {
                    Some(v) => println!("  {}={} (range={}..={})", spec.name, v, spec.min, spec.max),
                    None => println!(
                        "  {}=<unset> (default={} range={}..={})",
                        spec.name, spec.default_val, spec.min, spec.max
                    ),
                }
            }
            let extras = doc.unknown_entries();
            println!("  unknown_keys={}", extras.len());
            for (k, v) in extras {
                println!("    {k}={v}");
            }
            Ok(())
        }
        "get" => {
            if args.len() != 3 {
                return Err("usage: rev2-cli ini get <path> <key>".to_string());
            }
            let path = Path::new(&args[1]);
            let key = &args[2];
            let doc = ini::IniDoc::load(path).map_err(|e| e.to_string())?;
            let val = doc
                .get(key)
                .ok_or_else(|| ini::IniError::KeyNotFound(key.to_string()).to_string())?;
            println!("{val}");
            Ok(())
        }
        "set" => {
            if args.len() != 4 {
                return Err("usage: rev2-cli ini set <path> <key> <val>".to_string());
            }
            let path = Path::new(&args[1]);
            let (val, bak) =
                ini::set_key_atomic(path, &args[2], &args[3]).map_err(|e| e.to_string())?;
            match bak {
                Some(b) => println!("ok: {}={val} backup={}", args[2], b.display()),
                None => println!("ok: {}={val} backup=none (created)", args[2]),
            }
            Ok(())
        }
        other => Err(format!("unknown ini action '{other}' (expected status|get|set)")),
    }
}

fn print_single_arc(summary: &arc::ArcSummary) {
    let fname = summary
        .path
        .file_name()
        .and_then(|s| s.to_str())
        .unwrap_or("?");
    let bank = arc::classify_bank(fname);
    println!(
        "arc={} size={} ver={} bank={} entries={} lmt={}",
        fname,
        summary.file_size,
        summary.version,
        bank,
        summary.entries.len(),
        summary.lmt_count
    );

    let mut type_pairs: Vec<(u32, usize)> = summary.type_counts.iter().map(|(&k, &v)| (k, v)).collect();
    type_pairs.sort_by(|a, b| b.1.cmp(&a.1).then_with(|| a.0.cmp(&b.0)));
    let type_line = type_pairs
        .iter()
        .map(|(h, c)| {
            let ext = arc::known_type_ext(*h);
            if ext == "other" {
                format!("0x{h:08X}={c}")
            } else {
                format!("{ext}={c}")
            }
        })
        .collect::<Vec<_>>()
        .join(", ");
    println!("types: {type_line}");

    if summary.lmt_count > 0 {
        println!("lmt_entries ({}):", summary.lmt_count);
        for ent in summary.entries.iter().filter(|e| e.type_hash == arc::TYPE_HASH_LMT) {
            println!(
                "  {} z={} u={} f={} off=0x{:X}",
                ent.name, ent.zsize, ent.usize_bytes, ent.flags, ent.offset
            );
        }
    }
}

fn cmd_arc_scan(target: &Path) -> Result<(), String> {
    if target.is_file() {
        let summary = arc::scan_arc_file(target).map_err(|e| e.to_string())?;
        print_single_arc(&summary);
        return Ok(());
    }
    if !target.is_dir() {
        return Err(format!("target not found: {}", target.display()));
    }

    let files = arc::collect_arc_files(target).map_err(|e| e.to_string())?;
    let mut valid = 0usize;
    let mut invalid = 0usize;
    let mut total_entries = 0usize;
    let mut total_lmt = 0usize;
    let mut uwp_count = 0usize;
    let mut upl_count = 0usize;
    let mut lmt_banks = Vec::new();

    for path in &files {
        let fname = path.file_name().and_then(|s| s.to_str()).unwrap_or("?");
        match arc::scan_arc_file(path) {
            Ok(s) => {
                valid += 1;
                total_entries += s.entries.len();
                total_lmt += s.lmt_count;
                let bank = arc::classify_bank(fname);
                if bank == "uWp" {
                    uwp_count += 1;
                } else if bank == "uPl" {
                    upl_count += 1;
                }
                if bank != "other" && s.lmt_count > 0 {
                    lmt_banks.push(format!("{fname}({}/{})", s.entries.len(), s.lmt_count));
                }
            }
            Err(e) => {
                invalid += 1;
                eprintln!("INVALID {fname}: {e}");
            }
        }
    }

    println!(
        "dir={} arcs={} valid={} invalid={} entries={} lmt={} uWp={} uPl={}",
        target.display(),
        files.len(),
        valid,
        invalid,
        total_entries,
        total_lmt,
        uwp_count,
        upl_count
    );
    if !lmt_banks.is_empty() {
        println!("banks_with_lmt ({}): {}", lmt_banks.len(), lmt_banks.join(", "));
    }
    if invalid > 0 {
        return Err(format!("{invalid} invalid ARC file(s) detected"));
    }
    Ok(())
}

fn run(args: &[String]) -> Result<(), String> {
    if args.is_empty() || matches!(args[0].as_str(), "--help" | "-h" | "help") {
        print_help();
        return Ok(());
    }
    match args[0].as_str() {
        "verify" => {
            if args.len() != 2 {
                return Err("usage: rev2-cli verify <game_dir>".to_string());
            }
            cmd_verify(Path::new(&args[1]))
        }
        "ini" => cmd_ini(&args[1..]),
        "arc-scan" => {
            if args.len() != 2 {
                return Err("usage: rev2-cli arc-scan <file_or_dir>".to_string());
            }
            cmd_arc_scan(Path::new(&args[1]))
        }
        other => Err(format!("unknown subcommand '{other}' (run with --help)")),
    }
}

fn main() -> ExitCode {
    let args: Vec<String> = env::args().skip(1).collect();
    match run(&args) {
        Ok(()) => ExitCode::SUCCESS,
        Err(msg) => {
            eprintln!("error: {msg}");
            ExitCode::FAILURE
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn help_succeeds_and_unknown_subcommand_fails() {
        assert!(run(&["--help".to_string()]).is_ok());
        assert!(run(&[]).is_ok());
        assert!(run(&["nonexistent".to_string()]).is_err());
    }

    #[test]
    fn verify_rejects_missing_dir() {
        let missing = Path::new("C:\\rev2_cli_does_not_exist_9f2a");
        assert!(cmd_verify(missing).is_err());
    }

    #[test]
    fn ini_rejects_wrong_arity_and_bad_action() {
        assert!(cmd_ini(&[]).is_err());
        assert!(cmd_ini(&["status".to_string()]).is_err());
        assert!(cmd_ini(&["bogus".to_string()]).is_err());
    }
}
