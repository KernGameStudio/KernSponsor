use serde::{Deserialize, Serialize};
use std::collections::HashSet;

pub const LIMIT: usize = 512 * 1024;
pub type Result<T> = std::result::Result<T, Box<dyn std::error::Error + Send + Sync>>;

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
#[serde(deny_unknown_fields)]
pub struct Sponsor {
    pub package: String,
    pub creator: String,
}

pub fn validate(entries: &[Sponsor]) -> Result<()> {
    let mut seen = HashSet::new();
    for item in entries {
        if item.package.len() > 255
            || !item.package.split('.').all(|part| {
                !part.is_empty()
                    && part
                        .bytes()
                        .all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-')
            })
        {
            return Err("包名格式无效".into());
        }
        let name = &item.creator;
        if name.is_empty()
            || name.len() > 256
            || name.trim() != name
            || name.bytes().any(|b| b.is_ascii_control())
        {
            return Err("创作者名称无效".into());
        }
        if !seen.insert(&item.package) {
            return Err(format!("包名重复：{}", item.package).into());
        }
    }
    Ok(())
}

pub fn parse_whitelist(bytes: &[u8]) -> Result<Vec<Sponsor>> {
    if bytes.len() > LIMIT {
        return Err("白名单超过 512 KiB".into());
    }
    let entries: Vec<Sponsor> = serde_json::from_slice(bytes)?;
    validate(&entries)?;
    Ok(entries)
}

#[cfg(feature = "http")]
pub fn fetch_whitelist() -> Result<Vec<Sponsor>> {
    use std::{io::Read, time::Duration};
    const URL: &str =
        "https://api.github.com/repos/KernGameStudio/KernSponsor/contents/whitelist.json?ref=main";
    let response = ureq::AgentBuilder::new()
        .timeout(Duration::from_secs(15))
        .redirects(0)
        .build()
        .get(URL)
        .set("Accept", "application/vnd.github.raw+json")
        .set("Cache-Control", "no-cache")
        .set("User-Agent", "KernSponsor/1.0")
        .call()?;
    if response.status() != 200 {
        return Err(format!("GitHub HTTP {}", response.status()).into());
    }
    let mut bytes = Vec::new();
    response
        .into_reader()
        .take(LIMIT as u64 + 1)
        .read_to_end(&mut bytes)?;
    parse_whitelist(&bytes)
}
