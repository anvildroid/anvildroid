//! Explicit user-file export. The privileged service never receives a path.
use serde_json::Value;
use std::io::Write;
use std::os::unix::fs::{MetadataExt, OpenOptionsExt};
use std::path::Path;

const EXPORT_LIMIT: usize = 24 * 1024;

pub fn export(id: &str, package: &str, scheme_id: &str, revision: &str, path: &Path) -> Result<Value, String> {
    let report = crate::controller::request(crate::controller::Request::KeymapScheme {
        id: id.into(), package: package.into(), action: "export".into(),
        scheme_id: scheme_id.into(), name: String::new(), revision: revision.into(), content: String::new(),
    })?;
    if report["runtime_id"].as_str() != Some(id) || report["package"].as_str() != Some(package)
        || report["revision"].as_str() != Some(revision)
        || !report["schemes"].as_array().is_some_and(|schemes| schemes.iter().any(|s| s["id"].as_str() == Some(scheme_id))) {
        return Err("Scheme export does not match the selected runtime, app or revision".into());
    }
    let content = report["content"].as_str().ok_or("Scheme service returned no export content")?;
    let bytes = write_scheme(content, id, package, path)?;
    Ok(serde_json::json!({"runtime_id":id,"package":package,"scheme_id":scheme_id,"path":path,"bytes":bytes}))
}

fn write_scheme(content: &str, id: &str, package: &str, path: &Path) -> Result<usize, String> {
    if !path.is_absolute() || path.file_name().is_none() { return Err("Choose an absolute scheme export file path".into()); }
    if content.is_empty() || content.len() > EXPORT_LIMIT { return Err("Scheme export exceeds the 24 KiB limit".into()); }
    let envelope: Value = serde_json::from_str(content).map_err(|_| "Invalid scheme export JSON")?;
    let keys = ["format", "version", "name", "profile", "reference"];
    if !envelope.as_object().is_some_and(|o| o.len() == keys.len() && keys.iter().all(|k| o.contains_key(*k)))
        || envelope["format"] != "anvildroid-scheme" || envelope["version"].as_u64() != Some(1)
        || !envelope["name"].as_str().is_some_and(|name| !name.is_empty() && name.chars().count() <= 48 && !name.chars().any(char::is_control)) {
        return Err("Unsupported scheme export format".into());
    }
    let profile = envelope["profile"].as_str().ok_or("Missing scheme profile")?;
    let header: Vec<_> = profile.lines().next().unwrap_or("").split_whitespace().collect();
    if profile.len() > 16384 || !profile.ends_with('\n') || header.len() != 5 || header[0] != "ANVIL_KEYMAP"
        || !matches!(header[1], "1" | "2" | "3" | "4" | "5") || header[2] != id || header[3] != package
        || !header[4].parse::<usize>().is_ok_and(|count| count <= 64 && if header[1] == "5" {
            extras_valid(profile, count)
        } else {
            profile.lines().count() == count + 1
        }) {
        return Err("Scheme export profile does not match the selected runtime and app".into());
    }
    let reference = &envelope["reference"];
    if !reference.is_null() && !reference.as_object().is_some_and(|o| o.len() == 3
        && ["width", "height"].iter().all(|k| o.get(*k).and_then(Value::as_u64).is_some_and(|n| (1..=8192).contains(&n)))
        && matches!(o.get("orientation").and_then(Value::as_str), Some("portrait" | "landscape"))) {
        return Err("Invalid scheme reference dimensions".into());
    }
    // Match diagnostic export: choose a new local file, never overwrite or
    // follow a symlink/device/FIFO. This process runs with the GUI user's UID.
    let mut file = std::fs::OpenOptions::new().write(true).create_new(true).mode(0o600)
        .custom_flags(libc::O_NOFOLLOW | libc::O_NONBLOCK).open(path)
        .map_err(|e| format!("Choose a new scheme export filename: {e}"))?;
    if let Err(error) = file.write_all(content.as_bytes()).and_then(|_| file.write_all(b"\n")).and_then(|_| file.sync_all()) {
        if let (Ok(opened), Ok(named)) = (file.metadata(), path.symlink_metadata()) {
            if (opened.dev(), opened.ino()) == (named.dev(), named.ino()) { let _ = std::fs::remove_file(path); }
        }
        return Err(format!("Cannot write scheme export: {error}"));
    }
    Ok(content.len() + 1)
}

/// A V5 profile is V4 rows followed by one or more exact lines: an optional
/// leading `hints <10-100>` and `label <row> <hex>` lines with strictly
/// increasing rows. The hex is 1-12 bytes of ASCII 32-126, lower case.
/// The same grammar as `keymap-schema.h` and `parse_keymaps`.
fn extras_valid(profile: &str, count: usize) -> bool {
    let lines: Vec<&str> = profile.split('\n').collect();
    // `profile` ends with a newline, so the last piece is empty.
    if lines.len() < count + 3 || lines.len() > count + 2 + count + 1 { return false; }
    let mut last: Option<usize> = None;
    lines[count + 1..lines.len() - 1].iter().enumerate().all(|(position, line)| {
        if let Some(value) = line.strip_prefix("hints ") {
            return position == 0 && plain_number(value, 3).is_some_and(|n| (10..=100).contains(&n));
        }
        let Some((row, hex)) = line.strip_prefix("label ").and_then(|rest| rest.split_once(' ')) else { return false };
        let Some(row) = plain_number(row, 2) else { return false };
        if row >= count || last.is_some_and(|previous| row <= previous) { return false; }
        last = Some(row);
        let hex = hex.as_bytes();
        !hex.is_empty() && hex.len() <= 24 && hex.len() % 2 == 0 && hex.chunks(2).all(|pair| {
            let digit = |c: u8| match c { b'0'..=b'9' => Some(c - b'0'), b'a'..=b'f' => Some(c - b'a' + 10), _ => None };
            matches!((digit(pair[0]), digit(pair[1])), (Some(high), Some(low)) if (32..=126).contains(&(high * 16 + low)))
        })
    })
}

/// Decimal digits only, no sign, no leading zero, at most `width` digits.
fn plain_number(text: &str, width: usize) -> Option<usize> {
    if text.is_empty() || text.len() > width || !text.bytes().all(|c| c.is_ascii_digit())
        || (text.len() > 1 && text.starts_with('0')) { return None; }
    text.parse().ok()
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::os::unix::fs::{symlink, PermissionsExt};
    fn fixture() -> String {
        serde_json::json!({"format":"anvildroid-scheme","version":1,"name":"Keyboard",
            "profile":"ANVIL_KEYMAP 4 default com.test.game 0\n","reference":null}).to_string()
    }
    #[test]
    fn actual_file_export_is_private_roundtrippable_and_preserves_existing_targets() {
        let root = std::env::temp_dir().join(format!("anvil-scheme-export-{}",std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        let path = root.join("scheme.json"); let content = fixture();
        let bytes = write_scheme(&content,"default","com.test.game",&path).unwrap();
        let saved = std::fs::read(&path).unwrap(); assert_eq!(bytes,saved.len());
        assert_eq!(saved,format!("{content}\n").into_bytes());
        assert_eq!(std::fs::metadata(&path).unwrap().permissions().mode() & 0o777,0o600);
        let exported: Value = serde_json::from_slice(&saved).unwrap(); assert_eq!(exported["format"],"anvildroid-scheme");
        assert!(write_scheme(&content,"default","com.test.game",&path).is_err());
        let link=root.join("link.json");symlink(&path,&link).unwrap();
        assert!(write_scheme(&content,"default","com.test.game",&link).is_err());
        assert!(write_scheme(&content,"default","com.other.app",&root.join("wrong.json")).is_err());
        assert!(write_scheme(&content,"r-other","com.test.game",&root.join("scope.json")).is_err());
        assert!(write_scheme(&content,"default","com.test.game",Path::new("relative.json")).is_err());
        assert_eq!(std::fs::read(&path).unwrap(),saved);
        std::fs::remove_dir_all(root).unwrap();
    }
    /// Zoom is a V4 row of kind 10: the export passes its row through byte for byte.
    #[test]
    fn exports_a_profile_with_a_zoom_row_unchanged() {
        let row = "0 20000 30000 0 10 36384 30000 250 3 2 0 0 0 0 0 150 0 1 1 0 0 0 0 0 0 0 0 0 0 0 0";
        let profile = format!("ANVIL_KEYMAP 4 default com.test.game 1\n{row}\n");
        let content = serde_json::json!({"format":"anvildroid-scheme","version":1,"name":"Zoom",
            "profile":profile,"reference":null}).to_string();
        let path = std::env::temp_dir().join(format!("anvil-scheme-zoom-{}.json",std::process::id()));
        let _ = std::fs::remove_file(&path);
        write_scheme(&content,"default","com.test.game",&path).unwrap();
        let saved: Value = serde_json::from_slice(&std::fs::read(&path).unwrap()).unwrap();
        assert_eq!(saved["profile"].as_str(),Some(profile.as_str()));
        std::fs::remove_file(&path).unwrap();
        // The row count in the header still has to match, and V5 needs its extra lines.
        let other = std::env::temp_dir().join(format!("anvil-scheme-zoom-bad-{}.json",std::process::id()));
        for bad in [content.replace("com.test.game 1","com.test.game 2"),content.replace("ANVIL_KEYMAP 4","ANVIL_KEYMAP 5")] {
            assert!(write_scheme(&bad,"default","com.test.game",&other).is_err()); assert!(!other.exists());
        }
    }
    /// V5 adds labels and the hint opacity after the rows: exported byte for byte.
    #[test]
    fn exports_a_labelled_profile_unchanged_and_rejects_malformed_extra_lines() {
        let row = |key: u32| format!("{key} 20000 30000 0 0 0 0 50 1 0 1 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0 0\n");
        let scheme = |profile: &str| serde_json::json!({"format":"anvildroid-scheme","version":1,"name":"Labels",
            "profile":profile,"reference":null}).to_string();
        let rows = format!("ANVIL_KEYMAP 5 default com.test.game 2\n{}{}", row(57), row(19));
        let root = std::env::temp_dir().join(format!("anvil-scheme-labels-{}",std::process::id()));
        let _ = std::fs::remove_dir_all(&root); std::fs::create_dir_all(&root).unwrap();
        for (index, extras) in ["hints 60\nlabel 0 4a756d70\nlabel 1 52656c6f6164\n", "label 1 3c623e2026\n", "hints 100\n",
            "hints 10\n", "label 0 202020202020202020202020\n", "label 0 7e\nlabel 1 20\n"].into_iter().enumerate() {
            let profile = format!("{rows}{extras}");
            let path = root.join(format!("ok-{index}.json"));
            write_scheme(&scheme(&profile),"default","com.test.game",&path).unwrap();
            let saved: Value = serde_json::from_slice(&std::fs::read(&path).unwrap()).unwrap();
            assert_eq!(saved["profile"].as_str(),Some(profile.as_str()));
        }
        let ten = format!("ANVIL_KEYMAP 5 default com.test.game 11\n{}label 10 41\n",(0..11).map(|n| row(30 + n)).collect::<String>());
        write_scheme(&scheme(&ten),"default","com.test.game",&root.join("ten.json")).unwrap();
        let bad = root.join("bad.json");
        for extras in ["", "hints 9\n", "hints 101\n", "hints 050\n", "hints 50 \n", "hints  50\n", "hints 50\r\n", "hints +50\n",
            "hints 50\nhints 50\n", "label 0 41\nhints 50\n", "label 2 41\n", "label 00 41\n", "label 01 41\n", "label -0 41\n",
            "label 0 41\nlabel 0 42\n", "label 1 41\nlabel 0 42\n", "label 0 \n", "label 0\n", "label 0 4\n", "label 0 4A\n",
            "label 0 1f\n", "label 0 7f\n", "label 0 c3a9\n", "label 0 0a\n", "label 0 41 \n", " label 0 41\n", "label\t0 41\n",
            "label 0 41414141414141414141414141\n", "label 0 41\n\n", "name 0 41\n", "LABEL 0 41\n", "label 0 Jump\n"] {
            assert!(write_scheme(&scheme(&format!("{rows}{extras}")),"default","com.test.game",&bad).is_err(),"{extras:?}");
            assert!(!bad.exists());
        }
        // The extra lines belong to V5 only, and never stand in for missing rows.
        for profile in [format!("{rows}hints 60\n").replace("ANVIL_KEYMAP 5","ANVIL_KEYMAP 4"),
            format!("ANVIL_KEYMAP 5 default com.test.game 3\n{}{}hints 60\n",row(57),row(19))] {
            assert!(write_scheme(&scheme(&profile),"default","com.test.game",&bad).is_err(),"{profile:?}");
            assert!(!bad.exists());
        }
        std::fs::remove_dir_all(root).unwrap();
    }
    #[test]
    fn rejects_unsupported_oversized_and_malformed_export_before_creating_file() {
        let path=std::env::temp_dir().join(format!("anvil-scheme-invalid-{}.json",std::process::id()));
        for content in ["broken".to_string(),"x".repeat(EXPORT_LIMIT+1),fixture().replace("anvildroid-scheme","BlueStacks"),
            fixture().replace("\"version\":1","\"version\":true"),fixture().replace(" 0\\n"," 1\\n")] {
            assert!(write_scheme(&content,"default","com.test.game",&path).is_err()); assert!(!path.exists());
        }
    }
}
