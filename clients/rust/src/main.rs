fn main() -> kern_sponsor::Result<()> {
    let entries = kern_sponsor::fetch_whitelist()?;
    println!("共 {} 条记录", entries.len());
    for item in entries {
        println!("{}\t{}", item.package, item.creator);
    }
    Ok(())
}
