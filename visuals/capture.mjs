// Renders race.html frame by frame in headless Chrome and encodes an MP4 (H.264, 30 fps),
// the format LinkedIn and X take. Also saves a few still frames as PNG.
//
//   cd visuals && npm install && node capture.mjs [out.mp4]
//
// CHROME may point at a Chrome or Chromium executable; the default is Google Chrome on macOS.

import { spawn } from "node:child_process";
import { mkdirSync } from "node:fs";
import { dirname, resolve } from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import ffmpeg from "ffmpeg-static";
import puppeteer from "puppeteer-core";

const here = dirname(fileURLToPath(import.meta.url));
const out = resolve(process.argv[2] || resolve(here, "out/race.mp4"));
const fps = 30;
mkdirSync(dirname(out), { recursive: true });

const browser = await puppeteer.launch({
  executablePath: process.env.CHROME || "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  headless: true,
  args: ["--force-color-profile=srgb"],
});
const page = await browser.newPage();
await page.setViewport({ width: 1080, height: 1350, deviceScaleFactor: 1 });
await page.goto(pathToFileURL(resolve(here, "race.html")).href + "?capture");
const duration = await page.evaluate(() => window.DURATION);
const canvas = await page.$("canvas");

const encoder = spawn(ffmpeg, [
  "-y", "-loglevel", "error", "-f", "image2pipe", "-framerate", String(fps), "-i", "-",
  "-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "18", "-preset", "slow", "-movflags", "+faststart", out,
], { stdio: ["pipe", "inherit", "inherit"] });

const frames = Math.round(duration * fps);
const stills = new Set([4, 13, 22, Math.floor(duration) - 1].map(s => s * fps));
for (let f = 0; f < frames; f++) {
  await page.evaluate(t => window.render(t), f / fps);
  const png = await canvas.screenshot({ type: "png" });
  if (!encoder.stdin.write(png)) await new Promise(r => encoder.stdin.once("drain", r));
  if (stills.has(f)) await canvas.screenshot({ path: out.replace(/\.mp4$/, `-${f / fps}s.png`) });
  if (f % (fps * 5) === 0) process.stdout.write(`frame ${f}/${frames}\n`);
}
encoder.stdin.end();
await new Promise((ok, fail) => encoder.on("close", code => (code === 0 ? ok() : fail(new Error("ffmpeg " + code)))));
await browser.close();
console.log("wrote " + out);
