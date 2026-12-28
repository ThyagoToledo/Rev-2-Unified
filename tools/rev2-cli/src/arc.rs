//! Read-only MT Framework ARC v7 header and entry scanner.

use std::collections::BTreeMap;
use std::fmt;
use std::fs;
use std::path::{Path, PathBuf};

pub const ARC_MAGIC: &[u8; 4] = b"ARC\0";
pub const ARC_VERSION_V7: u16 = 7;
pub const ARC_HEADER_LEN: usize = 8;
pub const ARC_ENTRY_LEN: usize = 80;
pub const ARC_NAME_LEN: usize = 64;
pub const TYPE_HASH_LMT: u32 = 0x7682_0D81;

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ArcEntry {
    pub name: String,
    pub type_hash: u32,
    pub zsize: u32,
    pub usize_bytes: u32,
    pub flags: u8,
    pub offset: u32,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct ArcSummary {
    pub path: PathBuf,
    pub file_size: usize,
    pub version: u16,
    pub entries: Vec<ArcEntry>,
    pub lmt_count: usize,
    pub type_counts: BTreeMap<u32, usize>,
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub enum ArcError {
    Io(String),
    TruncatedHeader { actual: usize },
    BadMagic([u8; 4]),
    UnsupportedVersion(u16),
    TruncatedEntryTable { expected: usize, actual: usize },
    EntryOutOfBounds { index: usize, name: String, end: u64, file_size: usize },
}

impl fmt::Display for ArcError {
    fn fmt(&self, f: &mut fmt::Formatter<'_>) -> fmt::Result {
        match self {
            ArcError::Io(msg) => write!(f, "io error: {msg}"),
            ArcError::TruncatedHeader { actual } => {
                write!(f, "truncated ARC header: {actual} bytes (need {ARC_HEADER_LEN})")
            }
            ArcError::BadMagic(m) => {
                write!(f, "invalid ARC magic: {:02X} {:02X} {:02X} {:02X}", m[0], m[1], m[2], m[3])
            }
            ArcError::UnsupportedVersion(v) => write!(f, "unsupported ARC version: {v} (expected {ARC_VERSION_V7})"),
            ArcError::TruncatedEntryTable { expected, actual } => {
                write!(f, "truncated entry table: need {expected} bytes, have {actual}")
            }
            ArcError::EntryOutOfBounds { index, name, end, file_size } => {
                write!(f, "entry #{index} '{name}' exceeds file size: end={end} > {file_size}")
            }
        }
    }
}

pub fn known_type_ext(type_hash: u32) -> &'static str {
    match type_hash {
        TYPE_HASH_LMT => ".lmt",
        0x58A1_5856 => ".mod",
        0x241F_5DEB => ".tex",
        0x4E39_7417 => ".mrl",
        0x2749_C8A8 => ".mfx",
        0x1530_2EF4 => ".sdl",
        0x39C5_2040 => ".fsm",
        0x3E36_3245 => ".stp",
        0x2158_96C2 => ".efl",
        0x31B8_1AA5 => ".jex",
        0x6D5A_E854 => ".ean",
        0x22FA_09C5 => ".epv",
        0x272B_80EA => ".sbc",
        0x167D_BBFF => ".stq",
        0x1219_1BA1 => ".e2d",
        0x07F7_68AF => ".lfd",
        _ => "other",
    }
}

pub fn classify_bank(file_name: &str) -> &'static str {
    if file_name.starts_with("uWp") {
        "uWp"
    } else if file_name.starts_with("uPl") {
        "uPl"
    } else {
        "other"
    }
}

fn read_u16_le(buf: &[u8], off: usize) -> u16 {
    u16::from_le_bytes([buf[off], buf[off + 1]])
}

fn read_u32_le(buf: &[u8], off: usize) -> u32 {
    u32::from_le_bytes([buf[off], buf[off + 1], buf[off + 2], buf[off + 3]])
}

fn decode_entry_name(raw: &[u8]) -> String {
    let end = raw.iter().position(|&b| b == 0).unwrap_or(raw.len());
    raw[..end]
        .iter()
        .map(|&b| if b.is_ascii_graphic() || b == b' ' { b as char } else { '?' })
        .collect()
}

pub fn parse_arc_bytes(path: &Path, data: &[u8]) -> Result<ArcSummary, ArcError> {
    if data.len() < ARC_HEADER_LEN {
        return Err(ArcError::TruncatedHeader { actual: data.len() });
    }
    let magic = [data[0], data[1], data[2], data[3]];
    if &magic != ARC_MAGIC {
        return Err(ArcError::BadMagic(magic));
    }

    let version = read_u16_le(data, 4);
    if version != ARC_VERSION_V7 {
        return Err(ArcError::UnsupportedVersion(version));
    }

    let count = read_u16_le(data, 6) as usize;
    let table_len = count
        .checked_mul(ARC_ENTRY_LEN)
        .and_then(|n| n.checked_add(ARC_HEADER_LEN))
        .ok_or(ArcError::TruncatedEntryTable {
            expected: usize::MAX,
            actual: data.len(),
        })?;
    if data.len() < table_len {
        return Err(ArcError::TruncatedEntryTable {
            expected: table_len,
            actual: data.len(),
        });
    }

    let mut entries = Vec::with_capacity(count);
    let mut type_counts: BTreeMap<u32, usize> = BTreeMap::new();
    let mut lmt_count = 0usize;

    for i in 0..count {
        let base = ARC_HEADER_LEN + i * ARC_ENTRY_LEN;
        let name = decode_entry_name(&data[base..base + ARC_NAME_LEN]);
        let type_hash = read_u32_le(data, base + 64);
        let zsize = read_u32_le(data, base + 68);
        let raw_usize = read_u32_le(data, base + 72);
        let offset = read_u32_le(data, base + 76);

        let usize_bytes = raw_usize & 0x1FFF_FFFF;
        let flags = ((raw_usize >> 29) & 0x7) as u8;

        let end = (offset as u64).saturating_add(zsize as u64);
        if end > data.len() as u64 {
            return Err(ArcError::EntryOutOfBounds {
                index: i,
                name,
                end,
                file_size: data.len(),
            });
        }

        if type_hash == TYPE_HASH_LMT {
            lmt_count += 1;
        }
        *type_counts.entry(type_hash).or_insert(0) += 1;
        entries.push(ArcEntry {
            name,
            type_hash,
            zsize,
            usize_bytes,
            flags,
            offset,
        });
    }

    Ok(ArcSummary {
        path: path.to_path_buf(),
        file_size: data.len(),
        version,
        entries,
        lmt_count,
        type_counts,
    })
}

pub fn scan_arc_file(path: &Path) -> Result<ArcSummary, ArcError> {
    let data = fs::read(path).map_err(|e| ArcError::Io(format!("{}: {e}", path.display())))?;
    parse_arc_bytes(path, &data)
}

pub fn collect_arc_files(root: &Path) -> Result<Vec<PathBuf>, ArcError> {
    let mut out = Vec::new();
    let entries = fs::read_dir(root).map_err(|e| ArcError::Io(format!("{}: {e}", root.display())))?;
    for item in entries {
        let entry = item.map_err(|e| ArcError::Io(e.to_string()))?;
        let path = entry.path();
        if path.is_dir() {
            out.extend(collect_arc_files(&path)?);
        } else if path
            .extension()
            .and_then(|s| s.to_str())
            .map(|s| s.eq_ignore_ascii_case("arc"))
            .unwrap_or(false)
        {
            out.push(path);
        }
    }
    out.sort();
    Ok(out)
}

#[cfg(test)]
mod tests {
    use super::*;

    fn build_arc(version: u16, items: &[(&str, u32, u32, u32, u8, &[u8])]) -> Vec<u8> {
        let mut buf = Vec::new();
        buf.extend_from_slice(ARC_MAGIC);
        buf.extend_from_slice(&version.to_le_bytes());
        buf.extend_from_slice(&(items.len() as u16).to_le_bytes());

        let mut payload_offset = (ARC_HEADER_LEN + items.len() * ARC_ENTRY_LEN) as u32;
        let mut payloads = Vec::new();
        for &(name, hash, zsize, usize_b, flags, data) in items {
            let mut raw_name = [0u8; ARC_NAME_LEN];
            let nb = name.as_bytes();
            let copy_len = nb.len().min(ARC_NAME_LEN);
            raw_name[..copy_len].copy_from_slice(&nb[..copy_len]);
            buf.extend_from_slice(&raw_name);
            buf.extend_from_slice(&hash.to_le_bytes());
            buf.extend_from_slice(&zsize.to_le_bytes());
            let raw_usize = (usize_b & 0x1FFF_FFFF) | ((flags as u32 & 0x7) << 29);
            buf.extend_from_slice(&raw_usize.to_le_bytes());
            buf.extend_from_slice(&payload_offset.to_le_bytes());
            payloads.extend_from_slice(data);
            payload_offset += data.len() as u32;
        }
        buf.extend_from_slice(&payloads);
        buf
    }

    #[test]
    fn parses_valid_v7_with_lmt_and_flags() {
        let raw = build_arc(
            7,
            &[
                ("pl\\pl2300\\motion\\pl2300", TYPE_HASH_LMT, 4, 16, 5, b"LMT\0"),
                ("pl\\pl2300\\model\\pl2300", 0x58A1_5856, 3, 3, 2, b"MOD"),
            ],
        );
        let summary = parse_arc_bytes(Path::new("uPl2300.arc"), &raw).expect("valid arc");
        assert_eq!(summary.version, 7);
        assert_eq!(summary.entries.len(), 2);
        assert_eq!(summary.lmt_count, 1);
        assert_eq!(summary.entries[0].flags, 5);
        assert_eq!(summary.entries[0].usize_bytes, 16);
        assert_eq!(summary.entries[1].flags, 2);
        assert_eq!(classify_bank("uPl2300.arc"), "uPl");
        assert_eq!(classify_bank("uWp0100.arc"), "uWp");
        assert_eq!(classify_bank("uSm1857.arc"), "other");
    }

    #[test]
    fn parses_empty_v7_arc() {
        let raw = build_arc(7, &[]);
        let summary = parse_arc_bytes(Path::new("empty.arc"), &raw).expect("empty arc ok");
        assert_eq!(summary.entries.len(), 0);
        assert_eq!(summary.lmt_count, 0);
    }

    #[test]
    fn rejects_corrupt_and_truncated_archives() {
        assert!(matches!(
            parse_arc_bytes(Path::new("short.arc"), b"ARC"),
            Err(ArcError::TruncatedHeader { actual: 3 })
        ));
        assert!(matches!(
            parse_arc_bytes(Path::new("bad.arc"), b"XYZ\0\x07\x00\x00\x00"),
            Err(ArcError::BadMagic(_))
        ));
        assert!(matches!(
            parse_arc_bytes(Path::new("v8.arc"), b"ARC\0\x08\x00\x00\x00"),
            Err(ArcError::UnsupportedVersion(8))
        ));
        // Claims 1 entry, missing entry table bytes.
        assert!(matches!(
            parse_arc_bytes(Path::new("trunc.arc"), b"ARC\0\x07\x00\x01\x00\x00\x00"),
            Err(ArcError::TruncatedEntryTable { .. })
        ));
    }

    #[test]
    fn rejects_out_of_bounds_entry_payload_and_overflow() {
        let mut raw = build_arc(7, &[("a", TYPE_HASH_LMT, 100, 100, 0, b"1234")]);
        assert!(matches!(
            parse_arc_bytes(Path::new("oob.arc"), &raw),
            Err(ArcError::EntryOutOfBounds { index: 0, .. })
        ));

        // Force offset = u32::MAX to verify overflow-safe bounds check.
        let off_pos = ARC_HEADER_LEN + 76;
        raw[off_pos..off_pos + 4].copy_from_slice(&u32::MAX.to_le_bytes());
        assert!(matches!(
            parse_arc_bytes(Path::new("overflow.arc"), &raw),
            Err(ArcError::EntryOutOfBounds { index: 0, .. })
        ));
    }
}
