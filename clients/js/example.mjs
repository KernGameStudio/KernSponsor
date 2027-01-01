import { fetchWhitelist } from './whitelist.mjs';

const entries = await fetchWhitelist();
console.table(entries);
