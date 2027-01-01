# Kern Sponsor 客户端接入

Kern 开发团队维护的公开赞助白名单，供 AstroBox 和 SixOne 在应用审核时核验。开发者同意赞助方案后，由 Kern 管理员登记应用包名及公开创作者名称。平台读取白名单，无需仓库写入权限。

## 白名单

[whitelist.json](../whitelist.json) 是唯一正式数据源。以下内容仅演示格式。

```json
[
  {
    "package": "com.example.demo",
    "creator": "示例工作室"
  }
]
```

| 字段 | 约定 |
| --- | --- |
| `package` | 应用包名，取自应用清单。区分大小写且唯一，最多 255 个 ASCII 字符。各段允许英文字母、数字、下划线和连字符，用点分隔。 |
| `creator` | 创作者公开名称，UTF-8 编码，1 至 256 字节。去掉首尾空白，不含 ASCII 控制字符。 |

文件是 UTF-8 JSON 数组，大小上限 512 KiB。`[]` 表示当前没有登记应用。同一创作者的不同应用分开登记。名单及提交历史公开，请勿提交账单、联系方式、访问令牌等敏感信息。

## 平台接入

三个读取端都请求 [GitHub Contents API](https://docs.github.com/en/rest/repos/contents#get-repository-content) 中 `main` 分支上的文件，使用 `Accept: application/vnd.github.raw+json` 获取 JSON 数组。也可以[在浏览器中查看原始文件](https://raw.githubusercontent.com/KernGameStudio/KernSponsor/main/whitelist.json)。

```http
GET https://api.github.com/repos/KernGameStudio/KernSponsor/contents/whitelist.json?ref=main
Accept: application/vnd.github.raw+json
User-Agent: KernSponsor/1.0
```

核验时先从提交的应用中取得包名，再核对平台已经确认的创作者身份。公开显示名可能重名，不能单独证明包名归属。建议平台服务端集中拉取并缓存最近一次成功的结果。遇到限流、超时或内容错误时，保留上次结果并标注过期，或提示稍后复核。不要把请求失败当作空名单。

### JavaScript

[读取模块](./js/whitelist.mjs) 返回 `Promise<Array<{package: string, creator: string}>>`。可使用 Node.js 20+ 在仓库根目录运行 `node clients/js/example.mjs`。

```js
import { fetchWhitelist } from './clients/js/whitelist.mjs';

const entries = await fetchWhitelist();
const record = entries.find(item => item.package === 'com.example.demo');
console.log(record?.creator);
```

### Rust

[客户端](./rust/src/lib.rs) 提供阻塞函数 `fetch_whitelist()`，返回 `Result<Vec<Sponsor>>`。异步应用请在阻塞线程池中调用。运行示例用 `cargo run --locked --manifest-path clients/rust/Cargo.toml`。

```rust
fn main() -> kern_sponsor::Result<()> {
    let entries = kern_sponsor::fetch_whitelist()?;
    for app in entries {
        println!("{}  {}", app.package, app.creator);
    }
    Ok(())
}
```

### C

[头文件](./c/whitelist.h) 和 [实现](./c/whitelist.c) 使用 libcurl 和 Jansson，结构体数组由调用方在用完后释放。参考 [example.c](./c/example.c) 中的初始化与错误处理。Linux 安装对应开发包后可执行以下命令。

```sh
cd clients/c
cc -std=c11 -Wall -Wextra example.c whitelist.c $(pkg-config --cflags --libs libcurl jansson) -o list
./list
```

`kern_fetch(&list)` 成功返回 0，可按下标读取 `list.items[i].package` 和 `list.items[i].creator`。请传入初始化为 `{0}` 的空列表，使用后调用 `kern_free(&list)`。已有 HTTP 客户端时可以直接调用 `kern_parse(data, size, &list)`。
