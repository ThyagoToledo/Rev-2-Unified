//! Safe parser, validator, and atomic editor for `rev2_coop.ini`.

use std::fmt;
use std::fs::{self, File};
use std::io::Write;
use std::path::{Path, PathBuf};

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct KeySpec {
    pub name: &'static str,
    pub min: i64,
    pub max: i64,
    pub default_val: i64,
}

pub const KNOWN_KEYS: &[KeySpec] = &[
    KeySpec { name: "p2_guns", min: 0, max: 2, default_val: 0 },
    KeySpec { name: "loot_mode", min: 0, max: 1, default_val: 0 },
    KeySpec { name: "ammo_mult", min: 100, max: 300, default_val: 100 },
    KeySpec { name: "enemy_hp_mult", min: 100, max: 250, default_val: 100 },
    KeySpec { name: "split_keyboard", min: 0, max: 1, default_val: 0 },
    KeySpec { name: "split_layout", min: 0, max: 1, default_val: 0 },
];

pub fn find_spec(key: &str) -> Option<&'static KeySpec> {
    KNOWN_KEYS.iter().find(|spec| spec.name.eq_ignore_ascii_case(key))
}

#[derive(Debug, PartialEq, Eq)]
pub enum IniError {
    Io(String),
    UnknownKey(String),
    InvalidValue { key: String, value: String, min: i64, max: i64 },
    MalformedLine { line_no: usize, content: String },
    KeyNotFound(String),
}

impl fmt::Display for IniError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            IniError::Io(msg) => write!(f, "io error: {msg}"),
            IniError::UnknownKey(k) => write!(f, "unknown key: {k}"),
            IniError::InvalidValue { key, value, min, max } => {
                write!(f, "invalid value '{value}' for '{key}': expected integer in {min}..={max}")
            }
            IniError::MalformedLine { line_no, content } => {
                write!(f, "malformed INI line {line_no}: '{content}'")
            }
            IniError::KeyNotFound(k) => write!(f, "key not found: {k}"),
        }
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
enum LineKind {
    Raw,
    KeyValue { key: String, value: String },
}

#[derive(Clone, Debug)]
struct IniLine {
    text: String,
    kind: LineKind,
}

#[derive(Clone, Debug)]
pub struct IniDoc {
    lines: Vec<IniLine>,
    line_ending: &'static str,
    trailing_newline: bool,
}

impl IniDoc {
    pub fn parse(content: &str) -> Result<Self, IniError> {
        let line_ending = if content.contains("\r\n") { "\r\n" } else { "\n" };
        let trailing_newline = content.ends_with('\n');
        let mut lines = Vec::new();

        for (idx, raw_line) in content.lines().enumerate() {
            let trimmed = raw_line.trim();
            if trimmed.is_empty()
                || trimmed.starts_with(';')
                || trimmed.starts_with('#')
                || (trimmed.starts_with('[') && trimmed.ends_with(']'))
            {
                lines.push(IniLine {
                    text: raw_line.to_string(),
                    kind: LineKind::Raw,
                });
                continue;
            }

            let Some((k, v)) = raw_line.split_once('=') else {
                return Err(IniError::MalformedLine {
                    line_no: idx + 1,
                    content: raw_line.to_string(),
                });
            };
            let key = k.trim();
            if key.is_empty() {
                return Err(IniError::MalformedLine {
                    line_no: idx + 1,
                    content: raw_line.to_string(),
                });
            }
            let value = v.trim();
            if let Some(spec) = find_spec(key) {
                validate_value(spec, value)?;
            }

            lines.push(IniLine {
                text: raw_line.to_string(),
                kind: LineKind::KeyValue {
                    key: key.to_string(),
                    value: value.to_string(),
                },
            });
        }

        Ok(Self {
            lines,
            line_ending,
            trailing_newline,
        })
    }

    pub fn load(path: &Path) -> Result<Self, IniError> {
        let content = fs::read_to_string(path).map_err(|e| IniError::Io(format!("{}: {e}", path.display())))?;
        Self::parse(&content)
    }

    pub fn get(&self, key: &str) -> Option<&str> {
        self.lines.iter().rev().find_map(|line| match &line.kind {
            LineKind::KeyValue { key: k, value } if k.eq_ignore_ascii_case(key) => {
                Some(value.as_str())
            }
            _ => None,
        })
    }

    pub fn set_known(&mut self, key: &str, raw_value: &str) -> Result<i64, IniError> {
        let spec = find_spec(key).ok_or_else(|| IniError::UnknownKey(key.to_string()))?;
        let parsed = validate_value(spec, raw_value)?;
        let normalized = parsed.to_string();

        let mut updated = false;
        for line in &mut self.lines {
            if let LineKind::KeyValue { key: k, value } = &mut line.kind {
                if k.eq_ignore_ascii_case(spec.name) {
                    line.text = format!("{k}={normalized}");
                    *value = normalized.clone();
                    updated = true;
                }
            }
        }

        if !updated {
            self.lines.push(IniLine {
                text: format!("{}={normalized}", spec.name),
                kind: LineKind::KeyValue {
                    key: spec.name.to_string(),
                    value: normalized,
                },
            });
            self.trailing_newline = true;
        }

        Ok(parsed)
    }

    pub fn render(&self) -> String {
        let mut out = self
            .lines
            .iter()
            .map(|l| l.text.as_str())
            .collect::<Vec<_>>()
            .join(self.line_ending);
        if self.trailing_newline && !self.lines.is_empty() {
            out.push_str(self.line_ending);
        }
        out
    }

    pub fn unknown_entries(&self) -> Vec<(&str, &str)> {
        self.lines
            .iter()
            .filter_map(|line| match &line.kind {
                LineKind::KeyValue { key, value } if find_spec(key).is_none() => {
                    Some((key.as_str(), value.as_str()))
                }
                _ => None,
            })
            .collect()
    }
}

pub fn validate_value(spec: &KeySpec, raw_value: &str) -> Result<i64, IniError> {
    let parsed = raw_value.trim().parse::<i64>().map_err(|_| IniError::InvalidValue {
        key: spec.name.to_string(),
        value: raw_value.to_string(),
        min: spec.min,
        max: spec.max,
    })?;
    if parsed < spec.min || parsed > spec.max {
        return Err(IniError::InvalidValue {
            key: spec.name.to_string(),
            value: raw_value.to_string(),
            min: spec.min,
            max: spec.max,
        });
    }
    Ok(parsed)
}

pub fn backup_path_for(target: &Path) -> PathBuf {
    let mut os = target.as_os_str().to_os_string();
    os.push(".bak");
    PathBuf::from(os)
}

fn temp_path_for(target: &Path) -> PathBuf {
    let mut os = target.as_os_str().to_os_string();
    os.push(".tmp");
    PathBuf::from(os)
}

/// Validates key/value, backs up existing target to `<path>.bak`, and writes atomically (temp + rename).
pub fn set_key_atomic(path: &Path, key: &str, raw_value: &str) -> Result<(i64, Option<PathBuf>), IniError> {
    let spec = find_spec(key).ok_or_else(|| IniError::UnknownKey(key.to_string()))?;
    let mut doc = if path.exists() {
        IniDoc::load(path)?
    } else {
        IniDoc {
            lines: Vec::new(),
            line_ending: "\n",
            trailing_newline: true,
        }
    };

    let val = doc.set_known(spec.name, raw_value)?;
    let rendered = doc.render();

    let backup = if path.exists() {
        let bak = backup_path_for(path);
        fs::copy(path, &bak).map_err(|e| IniError::Io(format!("backup {}: {e}", bak.display())))?;
        Some(bak)
    } else {
        None
    };

    if let Some(parent) = path.parent() {
        if !parent.as_os_str().is_empty() && !parent.exists() {
            fs::create_dir_all(parent)
                .map_err(|e| IniError::Io(format!("mkdir {}: {e}", parent.display())))?;
        }
    }

    let tmp = temp_path_for(path);
    let write_res = (|| -> std::io::Result<()> {
        let mut f = File::create(&tmp)?;
        f.write_all(rendered.as_bytes())?;
        f.flush()?;
        f.sync_all()?;
        Ok(())
    })();

    if let Err(e) = write_res {
        let _ = fs::remove_file(&tmp);
        return Err(IniError::Io(format!("write temp {}: {e}", tmp.display())));
    }

    if let Err(e) = fs::rename(&tmp, path) {
        let _ = fs::remove_file(&tmp);
        return Err(IniError::Io(format!("atomic rename to {}: {e}", path.display())));
    }

    Ok((val, backup))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::{SystemTime, UNIX_EPOCH};

    fn unique_temp_path(label: &str) -> PathBuf {
        let nanos = SystemTime::now()
            .duration_since(UNIX_EPOCH)
            .map(|d| d.as_nanos())
            .unwrap_or(0);
        std::env::temp_dir().join(format!("rev2_cli_ini_{label}_{nanos}.ini"))
    }

    #[test]
    fn parses_known_and_preserves_unknown_and_comments() {
        let src = "; header comment\r\n[coop]\r\np2_guns=1\r\n# inline note\r\ncustom_flag=hello\r\nammo_mult=200\r\n";
        let doc = IniDoc::parse(src).expect("valid ini");
        assert_eq!(doc.get("p2_guns"), Some("1"));
        assert_eq!(doc.get("ammo_mult"), Some("200"));
        assert_eq!(doc.get("custom_flag"), Some("hello"));
        assert_eq!(doc.unknown_entries(), vec![("custom_flag", "hello")]);
        assert_eq!(doc.render(), src);
    }

    #[test]
    fn enforces_all_known_key_ranges() {
        let cases = [
            ("p2_guns", "0", true),
            ("p2_guns", "2", true),
            ("p2_guns", "3", false),
            ("p2_guns", "-1", false),
            ("loot_mode", "0", true),
            ("loot_mode", "1", true),
            ("loot_mode", "2", false),
            ("ammo_mult", "100", true),
            ("ammo_mult", "300", true),
            ("ammo_mult", "99", false),
            ("ammo_mult", "301", false),
            ("enemy_hp_mult", "100", true),
            ("enemy_hp_mult", "250", true),
            ("enemy_hp_mult", "99", false),
            ("enemy_hp_mult", "251", false),
            ("split_keyboard", "0", true),
            ("split_keyboard", "1", true),
            ("split_keyboard", "2", false),
            ("split_layout", "0", true),
            ("split_layout", "1", true),
            ("split_layout", "abc", false),
        ];
        for (k, v, ok) in cases {
            let spec = find_spec(k).expect("spec exists");
            assert_eq!(validate_value(spec, v).is_ok(), ok, "key={k} val={v}");
        }
    }

    #[test]
    fn rejects_malformed_and_out_of_range_lines() {
        assert!(matches!(
            IniDoc::parse("not_a_pair\n"),
            Err(IniError::MalformedLine { line_no: 1, .. })
        ));
        assert!(matches!(
            IniDoc::parse("ammo_mult=999\n"),
            Err(IniError::InvalidValue { .. })
        ));
    }

    #[test]
    fn set_atomic_creates_backup_and_preserves_unknowns() {
        let path = unique_temp_path("backup");
        let original = "; keep me\np2_guns=0\ncustom_note=preserve\n";
        fs::write(&path, original).expect("seed file");

        let (val, bak) = set_key_atomic(&path, "enemy_hp_mult", "175").expect("set ok");
        assert_eq!(val, 175);
        let bak_path = bak.expect("backup path expected");
        assert_eq!(fs::read_to_string(&bak_path).expect("read bak"), original);

        let updated = fs::read_to_string(&path).expect("read updated");
        assert!(updated.contains("; keep me"));
        assert!(updated.contains("p2_guns=0"));
        assert!(updated.contains("custom_note=preserve"));
        assert!(updated.contains("enemy_hp_mult=175"));

        // Rejected update must not modify the existing file.
        let err = set_key_atomic(&path, "p2_guns", "9");
        assert!(matches!(err, Err(IniError::InvalidValue { .. })));
        assert_eq!(fs::read_to_string(&path).expect("unchanged"), updated);

        let _ = fs::remove_file(&path);
        let _ = fs::remove_file(&bak_path);
    }

    #[test]
    fn set_atomic_rejects_unknown_key() {
        let path = unique_temp_path("unknown");
        let err = set_key_atomic(&path, "bogus_key", "1");
        assert!(matches!(err, Err(IniError::UnknownKey(_))));
        assert!(!path.exists());
    }
}
