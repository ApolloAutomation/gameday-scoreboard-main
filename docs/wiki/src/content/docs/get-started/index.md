---
title: "Get started"
description: "What Apollo Automation Pulse is, what you need, and the three steps from the box to your team's score on the wall."
sidebar:
  order: 1
---

Apollo Automation Pulse is an LED panel that shows your team's live score, game clock and next game. It follows the NFL, college football, MLB, minor league baseball, the NBA, the WNBA, men's college basketball, the NHL, the AHL, the ECHL, MLS and the Premier League, and golf's PGA Tour and LPGA Tour and racing's Formula 1 and NASCAR Cup Series. Once it's on your Wi-Fi it gets the scores by itself, from ESPN, and for minor league baseball from MLB's stats service and for the AHL and the ECHL from HockeyTech, with no hub, account or other computer to run.

<figure class="panel-shot" data-panel="128x64">

![Live football board on a 128x64 panel](../../../assets/panel/football-live-128x64.png)

<figcaption>Live game, 128x64. Badges stand in for the team logos. Drawn by the panel's software.</figcaption>
</figure>

It follows golf and racing too. Pick the PGA Tour or the LPGA Tour and the panel shows that tour's tournament and leaderboard. See [Golf](/using/golf/). Pick Formula 1 or the NASCAR Cup Series and it shows the race weekend, the order of each session and the race's winner. See [Racing](/using/racing/).

<figure class="panel-row">
<figure class="panel-shot" data-panel="128x64">

![Golf leaderboard during a round](../../../assets/panel/golf-leaderboard-128x64.png)

<figcaption>Golf, 128x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Race running order during a session](../../../assets/panel/racing-order-128x64.png)

<figcaption>Racing, 128x64</figcaption>
</figure>
<figcaption>A golf leaderboard during a round and a race in progress</figcaption>
</figure>

It isn't only for games. Under **Showing** on the device page, the panel can show [Weather](/using/weather/) at your home, the [Flight Tracker](/using/flights/) with the planes flying nearby, [Stocks & Crypto](/using/markets/) with up to eight prices, or the [F1](/using/f1/) display, in place of the Game Day board. On three or four panels in a row or two rows of two, one of them can sit in a [second area](/using/panel-sizes/#the-second-area) beside it. See [Showing](/using/brightness-and-clock/#showing-the-scoreboard-the-clock-or-another-display).

<figure class="panel-row">
<figure class="panel-shot" data-panel="64x64">

![Weather now on one 64x64 panel](../../../assets/panel/weather-now-64x64.png)

<figcaption>Weather, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="64x64">

![Nearest plane on one 64x64 panel](../../../assets/panel/flights-card-64x64.png)

<figcaption>Flight Tracker, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="64x64">

![Stocks & Crypto on one 64x64 panel](../../../assets/panel/markets-64x64.png)

<figcaption>Stocks & Crypto, 64x64</figcaption>
</figure>
<figcaption>Other displays on one panel, with a sample forecast, a sample plane and made-up prices. The airline's code stands in for its logo.</figcaption>
</figure>

Apollo Automation Pulse used to be called Game Day Scoreboard. The panel's address is still `gameday-xxxxxx.local`, with your panel's six characters, and Home Assistant lists it as **Game Day Scoreboard** and those six characters.

:::note[Coming in the next release]
When the panel updates to the next release, Home Assistant renames the device from `Game Day Scoreboard 2f6a70` to `Apollo Automation Pulse 2f6a70`, with your panel's six characters, unless you renamed it yourself. Its entity ids stay the same, so your automations and dashboards keep working. A panel on older firmware keeps the old device name, but its **Firmware** entity titles the update **Apollo Automation Pulse**.
:::

## What you need

- A panel running Apollo Automation Pulse: an [Apollo Automation M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix) (Rev6), a scoreboard75 controller board with its panel and power supply, or a board you built.
- A 2.4 GHz Wi-Fi network and its password. The panel can't join a 5 GHz network.
- A phone or laptop with a web browser.

Built your own on a MoonHub75 board or another ESP32-S3 board, or putting the firmware on an Apollo M-1? Start with the [DIY pages](/diy/).

## From the box to your team

1. **Plug it in.** Connect the power supply. After a few seconds the panel shows **SETUP** and a QR code that joins its own **Apollo Pulse** hotspot. See [Set up your panel](/get-started/setup/).
2. **Put it on your Wi-Fi.** Point your phone's camera at the QR code to join the hotspot, or join it from any phone or laptop, and pick your network on the page that opens. Right after an install, the installer's Wi-Fi dialog does it too. Both are on [Set up your panel](/get-started/setup/).
3. **Pick your team.** Once the panel is on your Wi-Fi, its QR code opens its own web page, the device page. Choose your team there, or from [Home Assistant](/using/home-assistant/). See [Pick your team](/get-started/pick-your-team/).

<figure class="panel-row">
<figure class="panel-shot" data-panel="128x64">

![Setup screen with the Wi-Fi join code](../../../assets/panel/setup-qr-128x64.png)

<figcaption>Setup, 128x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Code for the device page: scan to pick your team](../../../assets/panel/device-page-qr-128x64.png)

<figcaption>On your Wi-Fi, 128x64</figcaption>
</figure>
<figcaption>The code that joins the panel's hotspot, then the code that opens its device page</figcaption>
</figure>

The panel, its hotspot and the device page shorten the name to Apollo Pulse: the hotspot is named **Apollo Pulse** plus six letters and numbers, like `Apollo Pulse 2f6a70`, the start-up and setup screens say **APOLLO PULSE**, and the device page's heading and browser tab say **Apollo Pulse**.

:::note[Coming in the next release]
The device page's heading says **Apollo Automation Pulse**.
:::

That's all the setup there is, and there's no app to install. Before a game the panel shows the matchup and the start time. When the game starts it switches to the live board, celebrates scores, and stays on the final for a while before it looks up the next game.

<figure class="panel-shot" data-panel="128x64">

![Next-game card before kickoff](../../../assets/panel/football-pregame-128x64.png)

<figcaption>Before the game, 128x64. Badges stand in for the team logos.</figcaption>
</figure>

If something doesn't go to plan, [Help](/help/) covers the common problems and what the panel's messages mean.
