fn main() -> kern_sponsor::Result<()> {
    let list = kern_sponsor::fetch_allowlist()?;
    println!("{}，共 {} 条记录", list.updated_at, list.apps.len());
    for app in &list.apps {
        println!("{}\t{:?}", app.package, app.status);
    }
    println!(
        "示例付费应用可提审：{}",
        list.allows_submission("com.example.game1", true)
    );
    Ok(())
}
