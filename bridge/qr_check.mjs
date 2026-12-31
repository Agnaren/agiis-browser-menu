// Compares our QR codes with the encoder that ships inside npm. Usage: node qr_check.mjs qr_test.exe
import { execFileSync } from 'node:child_process'; import { createRequire } from 'node:module'; import { existsSync } from 'node:fs'; import { dirname, join } from 'node:path';
const dir = join(dirname(process.execPath), 'node_modules/npm/node_modules/qrcode-terminal/vendor/QRCode');
if (!existsSync(dir)) { console.log('no reference encoder in this npm'); process.exit(2); }
const require = createRequire(import.meta.url), QR = require(join(dir, 'index.js')), L = require(join(dir, 'QRErrorCorrectLevel.js')).L;
const texts = ['http://192.168.100.200:8765/#pin=012345', 'http://255.255.255.255:65535/#pin=999999', 'http://10.0.0.2:8765/', 'x', 'a'.repeat(78), 'https://255.255.255.255:65535/#link=0123456789abcdef0123456789abcdef'];
const ours = execFileSync(process.argv[2], texts).toString().trim().split(/\r?\n/);
let ok = 0;
texts.forEach((t, i) => { const q = new QR(4, L); q.addData(t); q.makeImpl(false, 0); const ref = q.modules.map(r => r.map(b => (b ? 1 : 0)).join('')).join(''); if (ref === ours[i]) ok++; else console.log('differs:', t); });
console.log(`${ok} of ${texts.length} QR codes match`); process.exit(ok === texts.length ? 0 : 1);
