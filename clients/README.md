# Kern 赞助白名单接入

AstroBox 和 SixOne 从 [allowlist.json](../allowlist.json) 读取 Kern 开发团队维护的授权状态。本规则只适用于**付费 Kern 快应用**。是否付费、是否使用 Kern 由平台根据审核资料判定。

## 审核与已购权益

以安装包 `manifest.json` 的 `package` 为准，区分大小写并完整匹配。应用名称和作者仅供人工核对。

| 应用情况 | 提审、上架、更新 | 已上架作品及购买权益 |
| --- | --- | --- |
| 免费应用或未使用 Kern | 跳过此项检查 | 不受本名单影响 |
| 付费 Kern 快应用，命中 `active` | 通过此项检查 | 正常销售 |
| 付费 Kern 快应用，命中 `revoked` | 不通过 | 平台下架并停止新购，已购用户保留原有权益 |
| 付费 Kern 快应用，未命中包名 | 不通过 | 未命中不代表明确撤销，不据此自动下架 |

下架仅以有效名单中明确的 `revoked` 为依据。平台通过原有订单或购买凭证确认已购权益，不能以当前白名单替代购买记录。客户端的提审检查不能用于已购用户的启动、下载或重新安装鉴权。

建议由平台服务端集中拉取并缓存最后一次成功的结果。网络失败、限流、解析失败、版本异常或非空名单突然变空时，保留最近一次有效名单并复核。没有可用名单时，将付费 Kern 快应用转为待核验，避免自动放行或批量下架。

## 文件格式

以下为格式示例，不代表实际授权。

```json
{
  "schema": 1,
  "updated_at": "2027-02-01T00:00:00Z",
  "apps": [
    {"package": "com.example.game1", "status": "active", "Astrobox": true, "SixOne": false},
    {
      "package": "com.example.game2",
      "status": "revoked",
      "Astrobox": true,
      "SixOne": true,
      "name": "示例游戏",
      "author": "示例作者",
      "revoked_at": "2027-02-01T00:00:00Z",
      "note": "取消授权"
    }
  ]
}
```

- 顶层必填 `schema`、`updated_at`、`apps`。当前版本为整数 1，时间使用 UTC，如 `2027-02-01T00:00:00Z`。文件使用 UTF-8，客户端读取上限为 512 KiB。
- 每条包含 `package`、`status`、`Astrobox` 和 `SixOne`。包名不可重复，最多 255 个 ASCII 字符，每段由英文、数字、下划线或连字符组成，段间用点分隔。
- `Astrobox` 和 `SixOne` 是各平台的登记标记，区分大小写，取 JSON 布尔值 `true` 或 `false`，可同时为真。撤销时保留原登记平台，授权状态以 `status` 为准。
- JS 使用原字段名，Rust 和 C 使用 `astrobox`、`six_one`。旧文件缺少的标记解析为 `false`，表示未确认登记。现有提审函数仍按包名和授权状态检查。
- `name`、`author`、`revoked_at` 和 `note` 均为选填字符串。不填写时直接省略字段。名单及历史公开，备注请勿写入个人信息、账单或内部资料。
- 取消授权时，保留原记录并把 `status` 从 `active` 改为 `revoked`。恢复授权时将原记录改回 `active`。每次发布均更新 `updated_at`。

## 获取与解析

三个客户端均从 [GitHub Contents API](https://docs.github.com/en/rest/repos/contents#get-repository-content) 拉取 `main` 上的最新文件。以下代码中最后一个布尔参数表示应用是否同时满足付费和使用 Kern 两项条件。返回值仅代表本项审核结果。

```http
GET https://api.github.com/repos/KernGameStudio/KernSponsor/contents/allowlist.json?ref=main
Accept: application/vnd.github.raw+json
User-Agent: KernSponsor/1.0
```

### JavaScript

[实现](./js/allowlist.mjs) 返回包含 `schema`、`updated_at` 和 `apps` 的对象。已有 JSON 文本可直接调用 `parseAllowlist(text)`。在仓库根目录运行 `node clients/js/example.mjs`，建议使用 Node.js 20+。

```js
import { fetchAllowlist, allowsSubmission } from './clients/js/allowlist.mjs';
const list = await fetchAllowlist();
const eligible = allowsSubmission(list, manifest.package, isPaid && usesKern);
```

### Rust

[客户端](./rust/src/lib.rs) 提供阻塞函数 `fetch_allowlist()`，返回 `Result<Allowlist>`。已有响应体时调用 `parse_allowlist(bytes)`。在仓库根目录运行 `cargo run --locked --manifest-path clients/rust/Cargo.toml`。

```rust
let list = kern_sponsor::fetch_allowlist()?;
let eligible = list.allows_submission(&manifest.package, is_paid && uses_kern);
```

### C

[头文件](./c/allowlist.h) 和 [实现](./c/allowlist.c) 使用 libcurl 和 Jansson。见 [完整示例](./c/example.c)。初始化 libcurl 后，将零初始化的 `KernAllowlist` 传给 `kern_fetch` 或 `kern_parse`。成功返回 0，失败时应暂缓核验。所有字符串和数组由 `kern_free` 统一释放。

```c
KernAllowlist list = {0};
if (kern_fetch(&list) == 0) {
    bool eligible = kern_allows_submission(&list, manifest_package, is_paid && uses_kern);
    kern_free(&list);
}
```

```sh
cd clients/c
cc -std=c11 -Wall -Wextra example.c allowlist.c $(pkg-config --cflags --libs libcurl jansson) -o list
./list
```
