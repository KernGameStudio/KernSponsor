import { fetchAllowlist, allowsSubmission } from './allowlist.mjs';
const list = await fetchAllowlist();
console.log(list.updated_at, list.apps.length);
console.table(list.apps);
console.log('示例付费应用可提审', allowsSubmission(list, 'com.example.game1', true));
