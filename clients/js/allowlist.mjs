const endpoint = 'https://api.github.com/repos/KernGameStudio/KernSponsor/contents/allowlist.json?ref=main';
const limit = 512 * 1024;

/** @typedef {{package:string,status:'active'|'revoked',Astrobox:boolean,SixOne:boolean,name?:string,author?:string,revoked_at?:string,note?:string}} App */
/** @typedef {{schema:1,updated_at:string,apps:App[]}} Allowlist */

function timestamp(s) {
  return typeof s === 'string' && /^\d{4}-\d\d-\d\dT\d\d:\d\d:\d\d(?:\.\d+)?Z$/.test(s)
    && Number.isFinite(Date.parse(s)) && new Date(s).toISOString().slice(0,19) === s.slice(0,19);
}

/** @returns {Allowlist} */
export function parseAllowlist(text) {
  if (new TextEncoder().encode(text).length > limit) throw Error('白名单超过 512 KiB');
  const list = JSON.parse(text);
  if (list?.schema !== 1 || !timestamp(list.updated_at) || !Array.isArray(list.apps))
    throw Error('名单版本、更新时间或应用列表无效');
  const seen = new Set();
  for (const item of list.apps) {
    const pkg = item?.package;
    if (typeof pkg !== 'string' || !/^[a-zA-Z0-9_-]+(?:\.[a-zA-Z0-9_-]+)*$/.test(pkg) ||
        pkg.length > 255 || seen.has(pkg)) throw Error('包名无效或重复');
    if (!['active','revoked'].includes(item.status)) throw Error('授权状态无效');
    for (const key of ['Astrobox','SixOne']) {
      if (!Object.hasOwn(item, key)) item[key] = false;
      if (typeof item[key] !== 'boolean') throw Error('上架平台字段无效：' + key);
    }
    for (const key of ['name','author','note']) {
      if (key in item && (typeof item[key] !== 'string' || /[\ud800-\udfff]|\x00/u.test(item[key])))
        throw Error('选填字段无效：' + key);
    }
    if ('revoked_at' in item && !timestamp(item.revoked_at)) throw Error('撤销时间无效');
    seen.add(pkg);
  }
  return list;
}

/** 仅用于提审、上架和更新，不用于判断已购权益。 */
export function allowsSubmission(list, manifestPackage, isPaidKern) {
  if (typeof isPaidKern !== 'boolean') throw Error('需要明确应用是否属于付费 Kern 快应用');
  return !isPaidKern || list.apps.some(a => a.package === manifestPackage && a.status === 'active');
}

/** @returns {Promise<Allowlist>} */
export async function fetchAllowlist() {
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
  return parseAllowlist(text + decoder.decode());
}
