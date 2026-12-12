---
title: "Panels and power"
description: "Which HUB75 panels the Apollo Automation Pulse firmware drives, how to chain two to four, and how to power them."
sidebar:
  order: 3
---

The firmware is made for the common indoor HUB75 panels with an E pin (1/32 scan). It drives one 64x64 panel; a 128x64 display, one 128x64 panel or two 64x64 panels side by side; three or four 64x64 panels side by side (192x64 or 256x64); or four in two rows of two (128x128). Other sizes, like 64x32, aren't supported.

## What the firmware expects

The display settings live in `firmware/gameday-common.yaml` and `firmware/controllers/moonhub75.yaml`:

| Setting | Value |
| --- | --- |
| Panel size | 64x64 pixels each |
| Chain | up to four panels: one row of one to four (`HORIZONTAL`), or two rows of two |
| Scan wiring | `STANDARD_TWO_SCAN` |
| Clock | 20 MHz |
| Color depth | 8 bits |

The arrangement the panel drives is the layout you pick, saved on the panel and applied each time it starts. Pixel pitch isn't part of these settings, so a 64x64 panel is driven the same way whatever its pitch. The firmware drives a 128x64 panel the same way as two 64x64 panels in a row.

## One to four panels

| You have | Pick | What the board shows |
| --- | --- | --- |
| One 64x64 panel | One 64x64 panel | Logos side by side, stacked scores |
| One 128x64 panel | One 128x64 panel | Logos at the edges with the records and timeout pips under them, big scores and the clock between them |
| Two 64x64 panels side by side | One 128x64 panel (the same choice) | Same as one 128x64 panel |
| Three 64x64 panels side by side | Three wide | The wide board spread across 192 pixels |
| Four 64x64 panels side by side | Four wide | The wide board spread across 256 pixels |
| Four 64x64 panels in two rows of two | Two rows of two | The 128x64 board on top, the second area underneath: the time, the date and a bigger ticker to start with |

<figure class="panel-row">
<figure class="panel-shot" data-panel="64x64">

![Live football board on one 64x64 panel](../../../assets/panel/football-live-64x64.png)

<figcaption>One panel, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x128">

![Clock and date under the game on a 2x2 panel](../../../assets/panel/second-area-clock-128x128.png)

<figcaption>Two rows of two, 128x128</figcaption>
</figure>
<figure class="panel-shot" data-panel="256x64">

![Live football board across four panels](../../../assets/panel/football-live-256x64.png)

<figcaption>Four panels, 256x64</figcaption>
</figure>
<figcaption>A live game on three layouts. Badges stand in for the team logos. Drawn by the panel's software.</figcaption>
</figure>

One firmware drives every layout. The [installer for boards on the MoonHub75 pinout](/diy/install/) offers one 64x64 panel or a 128x64 display, so the first start uses the right one. For three or four panels, install the one-panel build, then pick **Three wide**, **Four wide** or **Two rows of two** on the device page. You can change the layout there any time. See [Panel sizes](/using/panel-sizes/).

Two rows of two, and three or four in a row, can show something else beside the board: today's scores, a second team's game, other live games, the clock, or another display like F1, Stocks & Crypto, the Flight Tracker or Weather. See [The second area](/using/panel-sizes/#the-second-area).

With three or four panels:

- **Wi-Fi setup is through the hotspot only.** [Bluetooth setup from Home Assistant](/using/wifi/#adding-a-network) stays off to leave the panels the memory they need. Join the panel's hotspot from your phone's Wi-Fi list, by the name the setup screen shows. See [Connect your panel to Wi-Fi](/get-started/setup/).
- **Size the power supply for all the panels together.** Four panels at full brightness draw about four times what one does.

## Chain the panels

The firmware drives two or more panels as one chain. Wire the board to the input of the first panel, then run a ribbon cable from that panel's output to the input of the second. Set two side by side in one row, 128 pixels wide and 64 tall.

:::tip
If the two halves of the board show up in the wrong order, swap the two panels.
:::

**Three or four in a row** chain the same way: the board to the first panel's input, then each panel's output to the next panel's input. Seen from the back, where the cables are, the panel with the board is the left-hand end and the chain runs to the right, so seen from the front it's the right-hand end. If the parts of the board show in the wrong order, put the panels in the reverse order.

**Two rows of two** is one chain of four. Where each panel goes depends on which row, if any, is upside down, so pick the build you have under **How the rows are mounted** on the device page. Seen from the back, where the cables are:

- **Bottom row upside down**, the folded build: the panel with the board is top left and the second is top right. The bottom row is turned upside down, folded under the top row, with the third panel under the second and the fourth under the first, so every cable stays short. A new panel starts with this choice.
- **All upright**: every panel stands the right way up. The panel with the board is top left and the second is top right, then a longer cable runs from the second back across to the third, under the first. The fourth is under the second.
- **Top row upside down**: the top row is the one turned over. The panel with the board is top right and the second is top left, with the third under the second and the fourth under the first. Seen from the front, the panel with the board is top left.

If part of the board shows upside down, the choice doesn't match your wiring:

| You picked | What you see | Pick instead |
| --- | --- | --- |
| **Bottom row upside down** | The bottom half upside down | **All upright** |
| **Bottom row upside down** | Both halves upside down | **Top row upside down** |
| **All upright** | The bottom half upside down | **Bottom row upside down** |
| **All upright** | The top half upside down | **Top row upside down** |
| **Top row upside down** | Both halves upside down | **Bottom row upside down** |
| **Top row upside down** | The top half upside down | **All upright** |

If the bottom half's left and right sides are swapped with **All upright**, or each bottom panel shows its own part upside down with **Bottom row upside down**, every panel stands upright but the third sits under the second. The bottom row then runs the other way and no choice fixes it. Move the third panel under the first and the fourth under the second and keep **All upright**, or turn the bottom row upside down and pick **Bottom row upside down**.

## Change the layout

Open the Setup card on the device page (tap **Setup** if it's folded) and, under **Matrix**, click the picture that matches your panels. The page asks before it restarts the panel, which saves the choice and restarts with the new layout. For **Two rows of two**, pick **How the rows are mounted** under the pictures once the panel is back. Nothing needs reflashing.

<figure class="page-shot">

![The Matrix pictures in the Setup card](../../../assets/page/page-setup-matrix.png)

<figcaption>The Matrix pictures in the Setup card</figcaption>
</figure>

**Factory reset** returns the layout to the build's default. The one-panel build starts as one 64x64 panel. A board installed with the 128x64 choice switches to the one-panel build at its first update, so after a factory reset on that board, pick the 128x64 layout again.

## Power

Power the panels from a 5 V supply rated for them. The panel's listing gives the current it draws at full brightness; size the supply for the panel maker's rating, and add up every panel you chain. A supply that is fine for one or two can sag with four at full brightness, and the panel then holds its brightness down as described below.

A new install starts at about half brightness (128 of 255). Change it with the Brightness setting on the device page.

If the panel restarts twice in a row because its power dipped, as on a phone charger or a supply too weak for it, it holds its brightness at no more than about a quarter of full so it stays on. A small plug pulses in its top right corner, and every two minutes the bottom line says **Check power supply**, until you fix the supply and press **Clear** on the device page. A panel that runs hot dims itself a step at a time and says **Too warm, dimming** until it has cooled and is back at your brightness. See [Heat and power protection](/using/brightness-and-clock/#heat-and-power-protection).

## Ribbon cables and wiring checks

If part of the panel is dark or shows the wrong colors, reseat the ribbon cable at both ends first. R1, G1 and B1 carry the top half of the panel and R2, G2 and B2 the bottom half, so a problem in one half points at those three wires. If the whole panel flickers or the colors are off, try 5 V level shifters (see [Boards](/diy/boards/)).

To check every pixel, run the test screen described in [What you take on with your own board](/diy/whats-different/#check-every-pixel). For other symptoms, see [Troubleshooting](/help/troubleshooting/).
