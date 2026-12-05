/*
 * Chot chan: khong cho phep hardcode so cong COM (vi du COM + chu so) trong file VAN HANH.
 *
 *   node script/flash/check-com-literal.js
 *   node script/flash/check-com-literal.js --verbose
 *
 * Nguon duy nhat cua cong COM la .vscode/arduino.yaml (truong 'port:').
 * Moi file khac phai dung $port / script/flash/*.ps1 (resolver) — KHONG ghi so cong.
 *
 * Chi quet file duoc git track. Lich su (docs/) va file du lieu cu duoc allowlist.
 * Exit 1 neu con vi pham => dung duoc trong CI / VS Code task.
 */
'use strict';

const fs = require('fs');
const path = require('path');
const { execFileSync } = require('child_process');

const ROOT = path.resolve(__dirname, '..', '..');
const verbose = process.argv.includes('--verbose');

/* Pham vi kiem tra: file van hanh (rule, skill, agent, task, script, test tool). */
const SCOPE = [
    /^\.clinerules\//,
    /^\.dsh[\\/]skills\//,
    /^\.github\//,
    /^\.vscode[\\/]tasks\.json$/,
    /^script[\\/].*\.(ps1|js|json|md|bat|cmd)$/i,
    /^test[\\/]tools[\\/].*\.js$/i
];

/* Cho phep: nguon duy nhat + bien ban lich su + file du lieu cu. */
const ALLOW = [
    /^\.vscode[\\/]arduino\.yaml$/,          // nguon duy nhat cua 'port:'
    /^docs\//,                                // bao cao co ngay (bang chung lich su)
    /^script[\\/]16M_flash\//,                // script/tai lieu cu
    /^script[\\/]Huong Dan\.txt$/,            // huong dan su dung cu
    /^script[\\/]flash[\\/]check-com-literal\.js$/  // file nay dinh nghia allowlist
];

/* Chi bat "COM + chu so" (COM4), KHONG bat regex 'COM\d+' (khong phai so cu the). */
const LITERAL = /COM[0-9]+/i;

function listTrackedFiles() {
    try {
        const out = execFileSync('git', ['ls-files', '-z'], { cwd: ROOT, encoding: 'utf8', maxBuffer: 64 * 1024 * 1024 });
        return out.split('\0').filter(Boolean);
    }
    catch (error) {
        console.error('!! khong chay duoc "git ls-files" (' + error.message + ') - quet thu muc thay the.');
        const acc = [];
        (function walk(dir) {
            for (const entry of fs.readdirSync(path.join(ROOT, dir), { withFileTypes: true })) {
                const rel = (dir ? dir + '/' : '') + entry.name;
                if (/^(node_modules|\.git|\.build.*|\.release_build)/.test(rel)) continue;
                if (entry.isDirectory()) walk(rel);
                else acc.push(rel);
            }
        })('');
        return acc;
    }
}

const violations = [];
const checked = [];

for (const rel of listTrackedFiles()) {
    const norm = rel.replace(/\\/g, '/');
    if (!SCOPE.some(function (re) { return re.test(norm); })) continue;
    if (ALLOW.some(function (re) { return re.test(norm); })) continue;

    let text;
    try { text = fs.readFileSync(path.join(ROOT, rel), 'utf8'); }
    catch (e) { continue; }

    checked.push(norm);
    text.split(/\r?\n/).forEach(function (line, index) {
        if (LITERAL.test(line)) {
            violations.push(norm + ':' + (index + 1) + ': ' + line.trim());
        }
    });
}

if (verbose) {
    console.log('== Da kiem tra ' + checked.length + ' file van hanh');
    console.log('   Nguon duy nhat: .vscode/arduino.yaml (port:)');
    console.log('   Cho phep (allowlist): .vscode/arduino.yaml, script/tera_console/geen.INI');
    console.log('');
}

if (violations.length === 0) {
    console.log('OK  Khong co so cong COM hardcode trong ' + checked.length + ' file van hanh.');
    process.exit(0);
}

console.log('XX  Phat hien ' + violations.length + ' dong hardcode so cong COM:');
for (const v of violations) console.log('   ' + v);
console.log('');
console.log('=> Sua: dung $port (PS: Get-ConfiguredComPort), script wrapper trong script/flash/,');
console.log('   hoac \'<COMx>\' trong vi du tai lieu. Chi .vscode/arduino.yaml duoc chua so cong.');
process.exit(1);
