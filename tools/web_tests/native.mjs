// native.mjs - chạy "thiết bị" C++ (tools/pc_tests/device_native) từ Node, kể cả trên Windows qua WSL.
// Dựng trước:  make -C tools/pc_tests build/device_native   (trong Linux/WSL)
import { spawn } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

export const BIN = path.join(path.dirname(fileURLToPath(import.meta.url)), '..', 'pc_tests', 'build', 'device_native');
export const available = () => fs.existsSync(BIN);
export const WSL = process.platform === 'win32';
// Đường dẫn Windows -> đường dẫn trong WSL.
export const unixPath = (p) => WSL ? p.replace(/\\/g, '/').replace(/^([A-Za-z]):/, (_, d) => '/mnt/' + d.toLowerCase()) : p;

export function startDevice(args) {
  return WSL ? spawn('wsl', ['-d', process.env.WSL_DISTRO || 'Ubuntu-24.04', '--exec', unixPath(BIN), ...args], { stdio: ['pipe', 'pipe', 'inherit'] })
    : spawn(BIN, args, { stdio: ['pipe', 'pipe', 'inherit'] });
}
