// Runs editor in browser: node runner.js

const https = require('https');
const fs = require('fs');
const path = require('path');

module.paths.push(require('child_process').execSync('npm root -g').toString().trim());
const { chromium } = require('playwright');

const MIME = { '.html': 'text/html', '.js': 'text/javascript', '.wasm': 'application/wasm', '.css': 'text/css', '.svg': 'image/svg+xml' };
const ROOT_URL = '/fs/';
const REFS_URL = '/refs/';
const ROOT = path.join(__dirname, '..');
const SANDBOX = path.join(__dirname, 'sandbox');
const SANDBOX_BINARY = path.join(SANDBOX, 'binary_editor');

// Scenarios work with the copy of files, so the real ones are never changed
function restoreSandbox() {
    fs.rmSync(SANDBOX, { recursive: true, force: true, maxRetries: 10 });
    for (const dir of ['resources', 'tools', 'binary_editor/data']) {
        fs.cpSync(path.join(ROOT, dir), path.join(SANDBOX, dir), { recursive: true, filter: src => !['tmp', '__pycache__'].includes(path.basename(src)) });
    }
    fs.copyFileSync(path.join(__dirname, 'update_resources.py'), path.join(SANDBOX_BINARY, 'update_resources.py'));
}

function getFilePath(url) {
    if (url.startsWith(ROOT_URL)) {
        return path.join(SANDBOX, url.slice(ROOT_URL.length));
    }
    if (url.startsWith(REFS_URL)) {
        return path.join(REFS_DIR, url.slice(REFS_URL.length));
    }
    return path.join(url.startsWith('/data/') ? SANDBOX_BINARY : __dirname, url);
}

// Stand-in for FileSystemDirectoryHandle on repo root, files are accessed via ROOT_URL
function standInFileSystem(rootUrl) {
    const request = async (url, method, body) => {
        const response = await fetch(url, { method, body });
        if (response.ok == false) {
            throw new DOMException(url, 'NotFoundError');
        }
        return response;
    };

    class FileHandle {
        constructor(url, name) { Object.assign(this, { kind: 'file', url, name }); }
        async getFile() { return new File([await request(this.url, 'GET').then(r => r.blob())], this.name); }
        async createWritable() {
            const chunks = [];
            return { write: async data => chunks.push(data), truncate: async () => {}, close:() => request(this.url, 'PUT', new Blob(chunks)) };
        }
        remove() { return request(this.url, 'DELETE'); }
    }

    class DirectoryHandle {
        constructor(url, name) { Object.assign(this, { kind: 'directory', url, name }); }
        async queryPermission() { return 'granted'; }
        async getDirectoryHandle(name, options) {
            await request(this.url + name + '/', options?.create ? 'POST' : 'HEAD');
            return new DirectoryHandle(this.url + name + '/', name);
        }
        async getFileHandle(name, options) {
            if (options?.create != true) {
                await request(this.url + name, 'HEAD');
            }
            return new FileHandle(this.url + name, name);
        }
        async *values() {
            for (const { name, kind } of await request(this.url, 'GET').then(r => r.json())) {
                yield kind == 'directory' ? new DirectoryHandle(this.url + name + '/', name) : new FileHandle(this.url + name, name);
            }
        }
    }

    const root = new DirectoryHandle(rootUrl, 'root');
    const get = IDBObjectStore.prototype.get;

    window.showDirectoryPicker = async () => root;
    window.showSaveFilePicker = async options => options.startIn.getFileHandle(options.suggestedName + Object.values(options.types[0].accept)[0][0], { create: true });
		
    IDBObjectStore.prototype.get = function (key) {
        const result = get.call(this, key);
        if (key == 'rootDirectory') {
            Object.defineProperty(result, 'result', { value: root });
        }
        return result;
    };
}

const REFS_DIR = path.join(ROOT, 'testing', 'resources', 'editor_screenshot');
const PIXEL_THRESHOLD = 16;
const DIFFERENT_PIXELS_MAX = 16;
const WATCHDOG_TIME = 60000;

function countDifferentPixels(page, refName, frameName) {
    return page.evaluate(async ([urls, threshold]) => {
        const [a, b] = await Promise.all(urls.map(async url => {
            const bitmap = await createImageBitmap(await fetch(url, { cache: 'no-store' }).then(r => r.blob()));
            const context = new OffscreenCanvas(bitmap.width, bitmap.height).getContext('2d');
            context.drawImage(bitmap, 0, 0);
            return context.getImageData(0, 0, bitmap.width, bitmap.height);
        }));
        if (a.width != b.width || a.height != b.height) {
            return Infinity;
        }
        // Renderers can place a line 1px aside, so similar color is searched among the neighbors
        const hasSimilar = (src, dst, x, y) => {
            const at = (image, px, py, c) => image.data[(py * image.width + px) * 4 + c];
            for (let py = Math.max(y - 1, 0); py <= Math.min(y + 1, dst.height - 1); py++) {
                for (let px = Math.max(x - 1, 0); px <= Math.min(x + 1, dst.width - 1); px++) {
                    if ([0, 1, 2].every(c => Math.abs(at(src, x, y, c) - at(dst, px, py, c)) <= threshold)) {
                        return true;
                    }
                }
            }
            return false;
        };
        let result = 0;
        for (let y = 0; y < a.height; y++) {
            for (let x = 0; x < a.width; x++) {
                const i = (y * a.width + x) * 4;
                if ([0, 1, 2].some(c => Math.abs(a.data[i + c] - b.data[i + c]) > threshold)) {
                    result += !hasSimilar(a, b, x, y) || !hasSimilar(b, a, x, y);
                }
            }
        }
        return result;
    }, [[refName, frameName].map(name => REFS_URL + name), PIXEL_THRESHOLD]);
}

// Scene without UI is compared with '<name>_ref.png', mismatched frame is saved as '<name>_fail.png'
async function checkScreenshot(page, name) {
    await page.evaluate(async () => {
        for (let i = 0; i < 2; i++) {
            const stat = testing_scene_stat();
            uiEditor['engine.refresh']();
            while (testing_scene_stat() == stat) {
                await new Promise(requestAnimationFrame);
            }
        }
    });

    const refName = name + '_ref.png';
    const failName = name + '_fail.png';
    const hasRef = fs.existsSync(path.join(REFS_DIR, refName));
    const framePath = path.join(REFS_DIR, hasRef ? failName : refName);
    await page.locator('#render_target').screenshot({ path: framePath, style: '#editor { opacity: 0 !important; }' });

    if (hasRef == false) {
        console.log(`[SCREENSHOT] '${name}' has no reference, ref saved`);
        return true;
    }

    const count = await countDifferentPixels(page, refName, failName);
    if (count > DIFFERENT_PIXELS_MAX) {
        console.log(`[FAILED SCREENSHOT] '${name}' : ${count} different pixels, frame saved`);
        return false;
    }
    fs.unlinkSync(framePath);
    return true;
}

https.createServer({
    cert: fs.readFileSync(path.join(__dirname, 'cert.pem')),
    key: fs.readFileSync(path.join(__dirname, 'key.pem')),
}, (req, res) => {
    if (req.url == '/host_cmd_update') {
        require('child_process').execFileSync('python', [path.join(SANDBOX_BINARY, 'update_resources.py')], { cwd: SANDBOX, stdio: ['ignore', 'ignore', 'inherit'] });
        res.writeHead(200, { 'Content-Type': 'text/plain; charset=utf-8' });
        return res.end('done');
    }

    const url = decodeURIComponent(req.url);
    const filePath = getFilePath(url);
    const reply = (err, data) => {
        res.writeHead(err ? 404 : 200);
        res.end(data);
    };

    if (filePath.startsWith(SANDBOX + path.sep) == false && req.method != 'GET') {
        res.writeHead(403);
        return res.end();
    }
    if (req.method == 'PUT') {
        const chunks = [];
        req.on('data', chunk => chunks.push(chunk));
        req.on('end', () => {
            fs.mkdirSync(path.dirname(filePath), { recursive: true });
            fs.writeFile(filePath, Buffer.concat(chunks), reply);
        });
        return;
    }
    if (req.method == 'DELETE') {
        return fs.rm(filePath, { force: true }, reply);
    }
    if (req.method == 'POST') {
        return fs.mkdir(filePath, { recursive: true }, err => reply(err));
    }
    if (req.method == 'HEAD') {
        return fs.access(filePath, reply);
    }
    if (fs.statSync(filePath, { throwIfNoEntry: false })?.isDirectory()) {
        return fs.readdir(filePath, { withFileTypes: true }, (err, entries) => {
            reply(err, JSON.stringify(entries?.map(e => ({ name: e.name, kind: e.isDirectory() ? 'directory' : 'file' }))));
        });
    }

    fs.readFile(filePath, (err, data) => {
        res.writeHead(err ? 404 : 200, {
            'Content-Type': MIME[path.extname(url)] || 'application/octet-stream',
            'Cross-Origin-Embedder-Policy': 'credentialless',
            'Cross-Origin-Opener-Policy': 'same-origin',
        });
        res.end(data);
    });
}).listen(9002, async () => {
    const ci = process.env.CI != null;
    const browser = await chromium.launch({ headless: ci, args: ['--disable-gpu-compositing', ...(ci ? ['--use-angle=swiftshader', '--enable-unsafe-swiftshader'] : [])] });
    const page = await browser.newPage({ ignoreHTTPSErrors: true, viewport: { width: 1024, height: 1024 } });
    page.setDefaultTimeout(120000);

    page.on('close', () => process.exit(0));
    page.on('console', msg => console.log(msg.text()));
    page.on('pageerror', err => {
        console.log(err.message);
        process.exit(1);
    });
    page.on('crash', () => console.log('[PAGE CRASHED]'));

    await page.addInitScript(standInFileSystem, ROOT_URL);

    const cdp = await page.context().newCDPSession(page);
    await cdp.send('Debugger.enable');

    const withTimeout = promise => Promise.race([promise, new Promise(resolve => setTimeout(() => resolve('no response'), 5000))]);
    const probe = fn => withTimeout(page.evaluate(fn).catch(e => e.message));
    let passed = true;
    for (const [name, scenario] of Object.entries(require('./scenarios.js'))) {
        const watchdog = setTimeout(async () => {
            const evaluate = await probe(() => 'ok');
            const raf = await probe(() => new Promise(requestAnimationFrame).then(() => 'ok'));
            console.log(`[WATCHDOG] '${name}' exceeded ${WATCHDOG_TIME}ms, evaluate: ${evaluate}, raf: ${raf}`);
            const paused = new Promise(resolve => cdp.once('Debugger.paused', e => resolve(e.callFrames.map(f => `  ${f.functionName || '(anonymous)'} ${f.url}:${f.location.lineNumber + 1}:${f.location.columnNumber}`).join('\n'))));
            cdp.send('Debugger.pause').catch(() => {});
            console.log('[WATCHDOG] main thread stack:\n' + await withTimeout(paused));
            process.exit(1);
        }, WATCHDOG_TIME);
        await page.goto('about:blank');
        restoreSandbox();
        await page.goto('https://127.0.0.1:9002/editor.html');
        await page.waitForFunction(() => testing_visible('top_buttons') && testing_scene_stat().voxelMeshesCount != null);
        await page.evaluate(() => imports.env.js_suppress(true, false));
        console.log("--- Scenario started: " + name + " ---");
        await scenario(page);
        passed = await checkScreenshot(page, name) && passed;
        clearTimeout(watchdog);
    }

	console.log("--- Tests finished ---");
    await page.waitForTimeout(2000);
    process.exit(passed ? 0 : 1);

});
