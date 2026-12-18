// Saves a page of this folder as a PNG, at 1080 x 1350 (or WIDTH x HEIGHT), in headless Chrome.
//
//   node still.mjs levels.html out/levels.png

import { dirname, resolve } from "node:path";
import { mkdirSync } from "node:fs";
import { fileURLToPath, pathToFileURL } from "node:url";
import puppeteer from "puppeteer-core";

const here = dirname(fileURLToPath(import.meta.url));
const [page_, out_] = process.argv.slice(2);
const out = resolve(out_ || resolve(here, "out", page_.replace(/\.html$/, ".png")));
mkdirSync(dirname(out), { recursive: true });
const width = Number(process.env.WIDTH || 1080), height = Number(process.env.HEIGHT || 1350);

const browser = await puppeteer.launch({
  executablePath: process.env.CHROME || "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome",
  headless: true,
  args: ["--force-color-profile=srgb"],
});
const page = await browser.newPage();
await page.setViewport({ width, height, deviceScaleFactor: 2 });
await page.goto(pathToFileURL(resolve(here, page_)).href);
await page.screenshot({ path: out, clip: { x: 0, y: 0, width, height } });
await browser.close();
console.log("wrote " + out);
