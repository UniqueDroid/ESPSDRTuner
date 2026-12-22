# ESPsdrTuner brand book

ESPsdrTuner makes the radio inside the ESP32 visible. The brand shows exactly that: the folded trace of the board antenna becomes a spectrum, and a tuning needle stands in the strongest signal.

## Logo

- Use `logo.svg` on light and `logo-dark.svg` on dark backgrounds. On `yellow` the mark stands without its tile, as in the website header.
- Use `icon.svg` as app icon and profile picture. Below 32 px use `favicon.svg`, a simplified version with a single peak.
- The single-colour versions are for engraving, stamps, board silkscreen and monochrome displays.
- Keep clear space of about a quarter of the mark's height on all sides.
- Always write the name "ESPsdrTuner", as one word: ESP in capitals, sdr in lower case, Tuner with a capital T. Don't distort the mark, don't recolour the trace, and leave the needle in the highest peak.

## Colour

- `yellow` is the brand surface and is used large: a whole section, a tile, the current step. It is the yellow of the CYD board. Only `on-yellow` and `needle-on-yellow` go on top of it.
- `needle` belongs to the tuning needle alone. Don't use the red for errors, buttons or emphasis.
- `ground` and `surface` alternate between sections. Text is set in `ink`, explanatory text in `muted`.
- `fall-0` to `fall-4` are the waterfall's colour scale, exactly as in the firmware. Use them for measurement data, not as decoration.

## Type

- Saira Wide (`wide`) carries headings and readings, Saira (`text`) everything else. Both are free fonts under the SIL Open Font License.
- Numbers on the frequency scale and in readings use tabular figures so that nothing jumps.
- Write headings in sentence case. Don't highlight single words in colour.

## Form and layout

- The most important element is the tuner: a spectrum line on yellow with the scale and waterfall below it, crossed by the needle. It spans the full width and appears once per page.
- Everything else stays quiet: left-aligned, no shadows, no gradients. Lists are separated by a 2 px line in `line`.
- Buttons and code use `radius-sm`. Buttons are at least 44 px high.
- The focus ring is 3 px wide, in `focus`, with a 3 px gap. On yellow it uses `on-yellow`.
- Only the waterfall moves on its own. With "reduce motion" it stands still, and the needle can still be dragged.

## Voice

- Speak to people directly and say what they see or do: "Drag the needle", "Download the file".
- Be open about what doesn't work. "Tuner" sounds like a radio, so the page says that FM, shortwave and airband are not received.
- Always label simulated waterfalls as a simulation.
- A button keeps the same name everywhere: "Get the firmware".
- Everything on GitHub is in English. The website offers English and German.

## Icons

There is no icon set. Boards are drawn as simple outlines in their real colours, with a dark display as long as the firmware doesn't use it.

## Files in this folder

| Path | Contents |
| --- | --- |
| `logo/` | Logo, mark, app icon and favicon as SVG, with PNGs in `logo/png/` |
| `website/` | Website in English and German, no build step and no third-party servers. Open `index.html` directly; only the flasher needs a web server. |
| `tokens.json` | Colours, type sizes and spacing as data. `website/tokens.css` holds the colours, spacing, radii and fonts from it. |
| `strategy.md` | Who the site is for and what it should achieve |
| `readme-banner.svg` | Header image for the README on GitHub |
| `website/social-preview.png` | Preview image for GitHub and messengers, 1280 × 640 |

## Website

Address: [espsdrtuner.is-cool.dev](https://espsdrtuner.is-cool.dev/). The workflow `.github/workflows/pages.yml` publishes `branding/website/` on every change on `main`.

The section "Receiving in four steps" flashes boards from the browser with [ESP Web Tools](https://github.com/esphome/esp-web-tools) 10.5.2 (Apache-2.0). Its files are an unchanged copy of `dist/web` in `website/esp-web-tools/`. Each firmware has a `manifest.json` in `website/firmware/`. The `.bin` files are not in the repo: the workflow builds them from the commits named in it. To offer another state, change the commit there and the date in the manifest.

English is the default text in `index.html`. The German text is in `page.js`. Visitors choose with the EN / DE switch, and `?lang=de` or `?lang=en` links straight to a language.

If the site moves, update `canonical`, `og:url` and `og:image` in `website/index.html`. The last footer line credits Open Domains for the free address. Remove that part if the site leaves their domain.
