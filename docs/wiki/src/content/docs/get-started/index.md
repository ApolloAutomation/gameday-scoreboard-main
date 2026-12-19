---
title: "Get started"
description: "What Apollo Automation Pulse is, what you need, and the steps from the box to your team's score on the wall: install, Wi-Fi, panel size and team."
sidebar:
  order: 1
---

Apollo Automation Pulse (formerly Game Day Scoreboard) is firmware made for the [Apollo M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix). It shows your team's live score, game clock and next game. It follows the NFL, college football, MLB, minor league baseball, the NBA, the WNBA, men's college basketball, the NHL, the AHL, the ECHL, MLS and the Premier League, and golf's PGA Tour and LPGA Tour and racing's Formula 1 and NASCAR Cup Series. Once it's on your Wi-Fi it gets the scores by itself, from ESPN, and for minor league baseball from MLB's stats service and for the AHL and the ECHL from HockeyTech, with no hub, account or other computer to run.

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

It isn't only for games. Under **Showing** on the device page, the panel can show [Weather](/using/weather/) at your home, the [Flight Tracker](/using/flights/) with the planes flying nearby, [Stocks & Crypto](/using/markets/) with up to eight prices, or the [F1](/using/f1/) display, in place of the scoreboard. [Creator Stats](/using/creator-stats/) shows the subscriber and follower counts of your own YouTube, Bluesky, Mastodon and GitHub accounts. On three or four panels in a row or two rows of two, one of them can sit in a [second area](/using/panel-sizes/#the-second-area) beside it. See [Showing](/using/brightness-and-clock/#showing-the-scoreboard-the-clock-or-another-display).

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

:::note[Coming in the next release]
The Weather picture shows the moving scene behind the temperature that comes with the next release. See [Weather](/using/weather/#what-the-panel-shows).
:::

The panel's address is `gameday-xxxxxx.local`, with your panel's six characters, and Home Assistant lists it as **Apollo Automation Pulse** and those six characters.

## What you need

- An [Apollo Automation M-1 LED Matrix](https://apolloautomation.com/products/m-1-led-matrix) with a Rev6 controller. It can also run on a board you built yourself: see the [DIY pages](/diy/).
- For an M-1: a Windows, Mac, Linux or ChromeOS computer with Chrome or Edge, and a USB-C cable that carries data, to install the firmware once.
- A 2.4 GHz Wi-Fi network and its password. The panel can't join a 5 GHz network, but one name for both bands works.
- A phone or laptop with a web browser.

Putting the firmware on an Apollo M-1? See [Install Apollo Pulse on your M-1](/get-started/install-firmware/). Built your own, on the MoonHub75 pinout, the scoreboard75 controller board or another ESP32-S3 board? Start with the [DIY pages](/diy/).

## From the box to your team

1. **Install the firmware.** An Apollo M-1 comes with WLED. Install Apollo Automation Pulse on it once from your computer's browser, which takes about five minutes. See [Install Apollo Pulse on your M-1](/get-started/install-firmware/). Skip this if your panel already shows **APOLLO PULSE** when it starts.
2. **Put it on your Wi-Fi.** Right after the install, the installer's Wi-Fi step does it, and its **Visit Device** button opens the panel's page. Otherwise a panel that isn't on Wi-Fi yet shows two steps: join the panel's own **Apollo Pulse** hotspot from your phone's Wi-Fi list, then pick your network on the page that opens, or at `192.168.4.1`. See [Connect your panel to Wi-Fi](/get-started/setup/).
3. **Set the panel size, if it's bigger than one 64x64.** An M-1 starts set up for one 64x64 panel. On a 128x64 panel or more panels, pick yours under **Matrix** in the Setup card on the device page. See [Panel sizes](/using/panel-sizes/).
4. **Pick your team.** Once the panel is on your Wi-Fi, it shows its IP address and a QR code that opens its own web page, the device page. Choose your team there, or from [Home Assistant](/using/home-assistant/). See [Pick your team](/get-started/pick-your-team/).

Want WLED back later? See [Going back to WLED](/get-started/back-to-wled/).

<figure class="panel-row">
<figure class="panel-shot" data-panel="128x64">

![Setup screen: join the hotspot, then open 192.168.4.1](../../../assets/panel/setup-qr-128x64.png)

<figcaption>Setup, 128x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![To set it up, open the panel's address or scan the code](../../../assets/panel/device-page-qr-128x64.png)

<figcaption>On your Wi-Fi, 128x64</figcaption>
</figure>
<figcaption>The setup steps, then the panel's address and the code that opens its device page</figcaption>
</figure>

The panel, its hotspot and the device page's browser tab shorten the name to Apollo Pulse: the hotspot is named **Apollo Pulse** plus six letters and numbers, like `Apollo Pulse 2f6a70`, the start-up and setup screens say **APOLLO PULSE**, and the browser tab says **Apollo Pulse**. The device page's heading says **Apollo Automation Pulse**.

That's all the setup there is, and there's no app to install. Before a game the panel shows the matchup and the start time. When the game starts it switches to the live board, celebrates scores, and stays on the final for a while before it looks up the next game.

<figure class="panel-shot" data-panel="128x64">

![Next-game card before kickoff](../../../assets/panel/football-pregame-128x64.png)

<figcaption>Before the game, 128x64. Badges stand in for the team logos.</figcaption>
</figure>

If something doesn't go to plan, [Help](/help/) covers the common problems and what the panel's messages mean.
