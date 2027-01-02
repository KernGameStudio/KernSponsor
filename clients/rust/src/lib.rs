use serde::{Deserialize, Serialize};
use std::collections::HashSet;

pub const LIMIT: usize = 512 * 1024;
pub type Result<T> = std::result::Result<T, Box<dyn std::error::Error + Send + Sync>>;

#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize, Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Status {
    Active,
    Revoked,
}

#[derive(Debug, Clone, PartialEq, Eq, Serialize, Deserialize)]
pub struct App {
    pub package: String,
    pub status: Status,
    #[serde(rename = "Astrobox", default)]
    pub astrobox: bool,
    #[serde(rename = "SixOne", default)]
    pub six_one: bool,
    #[serde(
        default,
        skip_serializing_if = "Option::is_none",
        deserialize_with = "optional_string"
    )]
    pub name: Option<String>,
    #[serde(
        default,
        skip_serializing_if = "Option::is_none",
        deserialize_with = "optional_string"
    )]
    pub author: Option<String>,
    #[serde(
        default,
        skip_serializing_if = "Option::is_none",
        deserialize_with = "optional_string"
    )]
    pub revoked_at: Option<String>,
    #[serde(
        default,
        skip_serializing_if = "Option::is_none",
        deserialize_with = "optional_string"
    )]
    pub note: Option<String>,
}

fn optional_string<'de, D: serde::Deserializer<'de>>(
    d: D,
) -> std::result::Result<Option<String>, D::Error> {
    String::deserialize(d).map(Some)
}

#[derive(Debug, Clone, Serialize, Deserialize)]
pub struct Allowlist {
    pub schema: u32,
    pub updated_at: String,
    pub apps: Vec<App>,
}

impl Allowlist {
    /// 只检查提审、上架和更新环节的 Kern 授权。
    pub fn allows_submission(&self, manifest_package: &str, is_paid_kern: bool) -> bool {
        !is_paid_kern
            || self
                .apps
                .iter()
                .any(|app| app.package == manifest_package && app.status == Status::Active)
    }
}

fn timestamp(s: &str) -> bool {
    use time::{format_description::well_known::Rfc3339, OffsetDateTime};
    s.ends_with('Z')
        && s.as_bytes().get(10) == Some(&b'T')
        && OffsetDateTime::parse(s, &Rfc3339).is_ok()
}

pub fn parse_allowlist(bytes: &[u8]) -> Result<Allowlist> {
    if bytes.len() > LIMIT {
        return Err("白名单超过 512 KiB".into());
    }
    let list: Allowlist = serde_json::from_slice(bytes)?;
    if list.schema != 1 || !timestamp(&list.updated_at) {
        return Err("名单版本或更新时间无效".into());
    }
    let mut seen = HashSet::new();
    for item in &list.apps {
        if item.package.len() > 255
            || !item.package.split('.').all(|part| {
                !part.is_empty()
                    && part
                        .bytes()
                        .all(|b| b.is_ascii_alphanumeric() || b == b'_' || b == b'-')
            })
            || !seen.insert(&item.package)
        {
            return Err("包名无效或重复".into());
        }
        if item.revoked_at.as_deref().is_some_and(|s| !timestamp(s)) {
            return Err("撤销时间无效".into());
        }
        if [&item.name, &item.author, &item.note]
            .iter()
            .any(|v| v.as_deref().is_some_and(|s| s.contains('\0')))
        {
            return Err("选填字段包含空字符".into());
        }
    }
    Ok(list)
}

#[cfg(feature = "http")]
pub fn fetch_allowlist() -> Result<Allowlist> {
    use std::{io::Read, time::Duration};
    const URL: &str =
        "https://api.github.com/repos/KernGameStudio/KernSponsor/contents/allowlist.json?ref=main";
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
    parse_allowlist(&bytes)
}
