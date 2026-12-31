// Local preview with sample data. ViceLink serves the connected build.
import { createServer } from 'node:http';
import { readFile } from 'node:fs/promises';
const types = { 'vice.js': 'text/javascript', 'vice.css': 'text/css', 'index.html': 'text/html; charset=utf-8', 'style.css': 'text/css', 'app.js': 'text/javascript', 'net.js': 'text/javascript', 'cars.js': 'text/javascript', 'pages.js': 'text/javascript', 'lists.js': 'text/javascript', 'story.js': 'text/javascript', 'stats.js': 'text/javascript', 'player.js': 'text/javascript', 'neon.svg': 'image/svg+xml', 'icon.svg': 'image/svg+xml', 'manifest.webmanifest': 'application/manifest+json' };
createServer(async (req, res) => {
  const name = req.url.split('?')[0].slice(1) || 'index.html';
  if (!Object.hasOwn(types, name)) { res.writeHead(404).end(); return; }
  res.writeHead(200, { 'Content-Type': types[name], 'Cache-Control': 'no-store' }).end(await readFile(new URL('app/' + (name === 'net.js' ? 'mock.js' : name), import.meta.url)));
  console.log(req.socket.remoteAddress, name);
}).listen(8799, '127.0.0.1', () => console.log('ViceLink preview at http://127.0.0.1:8799'));
