const endpoint = 'https://api.github.com/repos/KernGameStudio/KernSponsor/contents/whitelist.json?ref=main';
const limit = 512 * 1024;

/** @typedef {{package: string, creator: string}} Sponsor */

/** @returns {Sponsor[]} */
export function parseWhitelist(text) {
  if (new TextEncoder().encode(text).length > limit) throw Error('白名单超过 512 KiB');
  const entries = JSON.parse(text);
  if (!Array.isArray(entries)) throw Error('白名单应为数组');
  const seen = new Set();
  for (const item of entries) {
    const pkg = item?.package;
    const name = item?.creator;
    if (typeof pkg !== 'string' || typeof name !== 'string' ||
        Object.keys(item).length !== 2 ||
        !/^[a-zA-Z0-9_-]+(?:\.[a-zA-Z0-9_-]+)*$/.test(pkg) ||
        pkg.length > 255 || !name || /^\p{White_Space}|\p{White_Space}$/u.test(name) ||
        /[\ud800-\udfff]/u.test(name) ||
        /[\x00-\x1f\x7f]/.test(name) ||
        new TextEncoder().encode(name).length > 256 || seen.has(pkg)) {
      throw Error('白名单条目格式错误或包名重复');
    }
    seen.add(pkg);
  }
  return entries;
}

/** @returns {Promise<Sponsor[]>} */
export async function fetchWhitelist() {
  const response = await fetch(endpoint, {
    headers: { Accept: 'application/vnd.github.raw+json' },
    cache: 'no-store', redirect: 'error', signal: AbortSignal.timeout(15000)
  });
  if (!response.ok) throw Error('GitHub HTTP ' + response.status);
  const reader = response.body.getReader();
  const decoder = new TextDecoder('utf-8', {fatal: true});
  let text = '', bytes = 0;
  while (true) {
    const {value, done} = await reader.read();
    if (done) break;
    bytes += value.length;
    if (bytes > limit) {
      await reader.cancel();
      throw Error('白名单超过 512 KiB');
    }
    text += decoder.decode(value, {stream: true});
  }
  return parseWhitelist(text + decoder.decode());
}
