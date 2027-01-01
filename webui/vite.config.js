import { defineConfig } from 'vite'
import vue from '@vitejs/plugin-vue'
import { readdirSync, readFileSync, writeFileSync } from 'node:fs'
import { join } from 'node:path'
import { gzipSync, constants } from 'node:zlib'

// The firmware embeds the build output (see platformio.ini / src/webui.cpp),
// so file names must be stable: dist/{index.html,main.js,main.css,favicon.ico}(.gz)
function gzipOutput() {
  let outDir
  return {
    name: 'gzip-output',
    apply: 'build',
    configResolved(config) { outDir = config.build.outDir },
    closeBundle() {
      for (const file of readdirSync(outDir)) {
        if (file.endsWith('.gz')) continue
        const data = readFileSync(join(outDir, file))
        writeFileSync(join(outDir, file + '.gz'), gzipSync(data, { level: constants.Z_BEST_COMPRESSION }))
      }
    }
  }
}

// Local testing against a real device without flashing:
//   HB_RF_ETH=http://<device> npm run dev   (or: npm run build && npx vite preview)
const device = process.env.HB_RF_ETH
const proxy = device
  ? Object.fromEntries(['/login.json', '/sysinfo.json', '/settings.json', '/ota_update', '/restart.json'].map(p => [p, { target: device, changeOrigin: true }]))
  : undefined

export default defineConfig({
  plugins: [vue(), gzipOutput()],
  server: { proxy },
  preview: { proxy },
  build: {
    outDir: 'dist',
    emptyOutDir: true,
    assetsDir: '',
    cssCodeSplit: false,
    assetsInlineLimit: 100000,
    modulePreload: false,
    rollupOptions: {
      output: {
        entryFileNames: 'main.js',
        chunkFileNames: 'main.js',
        codeSplitting: false,
        assetFileNames: (asset) => (asset.name || '').endsWith('.css') ? 'main.css' : '[name][extname]'
      }
    }
  }
})
