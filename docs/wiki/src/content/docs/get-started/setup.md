---
title: "Set up your panel"
description: "Plug in the panel, put it on your Wi-Fi from the installer or its own hotspot, and find its device page or add it to Home Assistant."
sidebar:
  order: 2
---

You need a phone or computer with a web browser, and your Wi-Fi password. It takes a few minutes.

## Plug it in

Connect the power supply that came with the panel. The panel lights up with its start-up screen: black, with **APOLLO PULSE** in light blue and Apollo, the Apollo Automation dog, beside the words. The full name is Apollo Automation Pulse. The panel, its hotspot and the device page's browser tab shorten it to Apollo Pulse. While the panel is busy, a green bar runs under the name, and under that the panel says what it's doing, starting with **Starting**. On a single 64x64 panel, Apollo and the words take turns, about 4 seconds each, with the bar as the ledge under his paws.

<figure class="panel-row">
<figure class="panel-shot" data-panel="64x64">

![Start-up on one 64x64 panel](../../../assets/panel/startup-64x64.gif)

<figcaption>Start-up on one panel, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Start-up screen with Apollo and the progress bar](../../../assets/panel/startup-128x64.png)

<figcaption>Start-up, 128x64</figcaption>
</figure>
<figcaption>The start-up screen, with Apollo and the bar. Drawn by the panel's software.</figcaption>
</figure>

On one or two panels, Apollo shows only while no QR code is up. On the setup screen the QR code takes his place and keeps its words as below: on the 128x64 panel the code has the left half, and the name sits beside it in two lines, **APOLLO / PULSE**, above the words. On a single 64x64 panel the code and the words take turns with no Apollo, and the name is in two lines above the words there too.

A panel that isn't on Wi-Fi yet then shows **SETUP** and starts its own Wi-Fi hotspot. In the moment before the hotspot is up, it says **SETUP / Starting / hotspot**, with no QR code. Then a QR code appears: it's the hotspot's Wi-Fi code, and the words say **SETUP / Scan to / join Wi-Fi**. On the 128x64 panel the QR code sits on the left half and the words sit beside it. On a single 64x64 panel there is no room for both, so the words and the QR code take turns: about 5 seconds of words, then 8 seconds of QR code.

<figure class="panel-row">
<figure class="panel-shot" data-panel="64x64">

![Setup on one 64x64 panel](../../../assets/panel/setup-turns-64x64.gif)

<figcaption>Setup on one panel, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Setup starting the hotspot](../../../assets/panel/setup-starting-128x64.png)

<figcaption>Starting the hotspot, 128x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Setup screen with the Wi-Fi join code](../../../assets/panel/setup-qr-128x64.png)

<figcaption>The hotspot's code, 128x64</figcaption>
</figure>
<figcaption>The setup screens. This code is a sample: scan the one on your panel.</figcaption>
</figure>

Point the camera of any iPhone or Android phone at the QR code and tap to join, then pick your Wi-Fi network on the setup page, as below. Your phone's camera and browser are all you need, with no app to install. The installer's Wi-Fi dialog sets the panel up too.

## Put it on Wi-Fi from the installer

If you just installed the firmware from your browser, the installer offers to put the panel on your Wi-Fi as soon as the install finishes. Enter your network name and password in that dialog and the panel joins. Then [pick your team](/get-started/pick-your-team/) on its device page.

## Use the panel's hotspot

While it shows SETUP, the panel also starts its own Wi-Fi network, named **Apollo Pulse** plus six letters and numbers, like `Apollo Pulse 2f6a70`. Once the hotspot is up, the panel takes a turn showing **Join Wi-Fi / Apollo Pulse** and those six characters, so you know which network is yours. Two panels in one house each get their own name.

<figure class="panel-row">
<figure class="panel-shot" data-panel="64x64">

![The hotspot name on one 64x64 panel](../../../assets/panel/join-wifi-64x64.png)

<figcaption>The hotspot's name, 64x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![The panel's hotspot name beside its join code](../../../assets/panel/join-wifi-128x64.png)

<figcaption>The hotspot's name and code, 128x64</figcaption>
</figure>
<figcaption>Your panel shows its own six characters in place of 2f6a70</figcaption>
</figure>

After **Reset Wi-Fi** or **Factory reset** on the device page, the page's message tells you to join the panel's `Apollo Pulse 2f6a70` Wi-Fi.

1. Join that network. On a phone, point the camera at the QR code on the panel and tap to join; on a 64x64 panel, wait for the code's turn. Or pick the network from the Wi-Fi list on any phone or laptop. A setup page opens. If it doesn't, tap your phone's notification to sign in to the network, or open `192.168.4.1` in a browser. If your phone says the network has no internet, choose to stay connected.
2. Pick your Wi-Fi network and enter the password.
3. Save.

While your phone is on the panel's hotspot, `192.168.4.1` shows the setup page, and so does the check for internet a phone makes as it joins, which is what makes the page open by itself. That holds on a new panel, after a [Reset Wi-Fi](/using/buttons-and-resets/#reset-wi-fi) and on a panel that lost its Wi-Fi. Open `192.168.4.1` rather than a site you know: most sites start with `https://`, and those show an error on the hotspot instead of the setup page. If the page still doesn't open, see [The setup page doesn't open](/help/troubleshooting/#the-setup-page-doesnt-open).

The panel joins your Wi-Fi. Then [pick your team](/get-started/pick-your-team/) on its device page.

While it joins, a new panel says **JOINING** and the name of the network you picked. If it says **Can't join** after about 30 seconds, check the password, scan the QR code again and give it the network once more.

<figure class="panel-row">
<figure class="panel-shot" data-panel="128x64">

![Joining the home Wi-Fi](../../../assets/panel/joining-128x64.png)

<figcaption>Joining, 128x64</figcaption>
</figure>
<figure class="panel-shot" data-panel="128x64">

![Can't join the Wi-Fi, with the hotspot's join code](../../../assets/panel/cant-join-128x64.png)

<figcaption>Can't join, 128x64</figcaption>
</figure>
<figcaption>JOINING while it joins, then Can't join if it doesn't get on</figcaption>
</figure>

## Pick your team, or add it to Home Assistant

Once the panel is on your Wi-Fi, its own web page, the device page, holds every setting. To open it, scan the QR code the panel shows with your phone's camera, or open the address it shows in a browser (both below). Your phone or computer has to be on the same Wi-Fi. See [The device page](/using/device-page/).

If you run Home Assistant, it finds the panel as a new ESPHome device, and picking a team or a mode there sets the panel up too. Home Assistant lists it as **Game Day Scoreboard** and its six characters, like `Game Day Scoreboard 2f6a70`, the panel's name from before it was called Apollo Automation Pulse, so look for that name. You can rename it in Home Assistant. See [Home Assistant](/using/home-assistant/).

:::note[Coming in the next release]
A panel on the next release shows up in Home Assistant as **Apollo Automation Pulse** and its six characters, like `Apollo Automation Pulse 2f6a70`. A panel on older firmware still shows the old name.
:::

## The Game Day app

The Game Day app is a separate phone app that Apollo Automation does not maintain. The panel doesn't show a QR code for it or send you to it, and you don't need it. It may not find panels running this firmware, so use the steps above if it doesn't. Where it does find a new panel, you can set it up over Bluetooth, except on a panel set up for three or four panels, which keeps Bluetooth off to leave the panels the memory they need. The app lists it as a new panel nearby:

1. Tap the panel to set it up.
2. Pick your Wi-Fi network from the list. The list comes from the panel itself, strongest network first, so it shows what the panel can actually reach.
3. Enter the password.

While the panel joins, it shows **JOINING** and the name of the network the app sent it. If that's the wrong network, you can see it right there. Once the panel is on your Wi-Fi, the app lets you pick your team.

## Use 2.4 GHz Wi-Fi

The panel only joins 2.4 GHz networks. If your router has separate names for 2.4 GHz and 5 GHz, pick the 2.4 GHz one.

Use your main network, not a guest network. A guest network can let the panel join but keep your phone from reaching it afterwards.

Some bar, hotel and dorm Wi-Fi lets the panel join and then wants a sign-in on a web page before anything else gets through. The panel can't sign in to those pages. On a network like that it says **Wi-Fi needs / sign-in / use home or / a hotspot** with a QR code that opens the panel's device page by its IP address. Set it up on a home network or a phone hotspot instead. [Reset Wi-Fi](/using/buttons-and-resets/#reset-wi-fi) puts it back into setup so you can: scan the QR code from a phone on the same Wi-Fi and tap **Reset Wi-Fi** in the Device card. Some of these networks keep devices from reaching each other, and then the page won't open; hold the button on the controller and let go between 10 and 20 seconds to reset Wi-Fi instead. The message goes away by itself once scores come through.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi needs a sign-in](../../../assets/panel/wifi-sign-in-128x64.png)

<figcaption>Wi-Fi needs a sign-in, 128x64</figcaption>
</figure>

## What the panel shows once it's online

Right after it joins your Wi-Fi, the panel shows a QR code that opens its own device page, at its IP address, like `http://192.168.1.50`. Point your phone's camera at it and tap the link to pick your team, with no app and no `.local` name to type. Your phone has to be on the same Wi-Fi as the panel. On the 128x64 panel the words **Scan to / pick your / team** sit beside the code.

On the 128x64 panel, the name sits beside the QR code in two lines, **APOLLO / PULSE**, above **Scan to / pick your / team**. Once the panel is on Wi-Fi and not busy, here and on the address's turn, a thin orange line under the name stands in for the green bar.

<figure class="panel-shot" data-panel="128x64">

![Code for the device page: scan to pick your team](../../../assets/panel/device-page-qr-128x64.png)

<figcaption>The code for the device page, 128x64. Scan the one on your panel, not this sample.</figcaption>
</figure>

After about 13 seconds the panel's address takes a 5 second turn: **Open gameday-2f6a70.local**, with your panel's own six characters. That address is the device page too, by name. The six characters are the same ones in the hotspot's name. Open the address in a browser on any phone or computer on the same Wi-Fi to pick your team and change settings. See [The device page](/using/device-page/).

<figure class="panel-shot" data-panel="128x64">

![The device page's address](../../../assets/panel/device-page-address-128x64.png)

<figcaption>The address's turn, 128x64</figcaption>
</figure>

<figure class="page-shot phone">

![The device page on a phone](../../../assets/page/page-home-phone.png)

<figcaption>The device page on a phone. It has the next release's heading, and team logos are left out here.</figcaption>
</figure>

A new panel keeps the QR code and the address up for 45 seconds, or until you pick a team. A panel that already has a team shows them once, for about 18 seconds, every time it starts. Then it says **Looking up scores** while the first scoreboard loads, for up to 10 seconds. If a game is live when a panel that already has a team joins Wi-Fi, the scoreboard comes up as soon as it's ready instead of waiting out the QR code.

<figure class="panel-shot" data-panel="128x64">

![Looking up scores](../../../assets/panel/looking-up-scores-128x64.png)

<figcaption>Looking up scores, 128x64</figcaption>
</figure>

Once the QR code and the address go, or straight away over a live game, the ticker starts with the panel's IP address and `.local` name for 30 seconds, like **IP 192.168.1.50 | gameday-2f6a70.local**. Both open the device page from a phone or computer on the same Wi-Fi; use the IP address if your phone won't open the `.local` one.

Until you pick a team or a mode, the ticker along the bottom also says **Pick a team at** followed by the panel's IP address, like `192.168.1.50`.

To see the address again any time, hold the button on the controller for about 1.5 seconds and let go. The panel shows its full address and IP address for 20 seconds. More on the button in [Buttons and resets](/using/buttons-and-resets/).

<figure class="panel-shot" data-panel="128x64">

![The address shown while the button is pressed](../../../assets/panel/button-address-128x64.png)

<figcaption>The address after holding the button, 128x64</figcaption>
</figure>

:::tip
To skip the QR code and the address when the panel starts, turn off **Show how to connect when the panel starts** in the Setup card on the device page. A panel that has a team then goes straight to the scoreboard, and the ticker doesn't start with the address. A new panel still shows the QR code, without the address, so you can pick one.
:::

## New router or Wi-Fi password

When the panel loses its Wi-Fi for more than about 10 seconds, it covers the score and says **Wi-Fi / lost / reconnecting**, with no QR code, while it tries to get back on. A shorter drop, like a mesh system moving the panel to another access point, never covers the score. If the router was only down, there's nothing to do: the panel rejoins by itself once it's back.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi lost, reconnecting](../../../assets/panel/wifi-lost-128x64.png)

<figcaption>Wi-Fi lost, 128x64</figcaption>
</figure>

For a new router or password, use the panel's **Apollo Pulse** hotspot. It comes up within a few minutes of the panel losing Wi-Fi, and then the panel says **Wi-Fi / lost / scan to fix** with the hotspot's QR code, and takes turns showing the hotspot's name. Scan the code with your phone's camera, or join the hotspot as above, and give the panel the new network or password on the page that opens.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi lost, with the hotspot's join code](../../../assets/panel/wifi-lost-fix-128x64.png)

<figcaption>Wi-Fi lost, with the hotspot's code, 128x64</figcaption>
</figure>

If you use the Game Day app: about 30 seconds into the outage the panel turns Bluetooth back on, so the app can find it (with three or four panels it stays off), and you give it the new network or password the same way as the first time. If the app hands the panel a wrong password while it's in an outage, the panel goes back to the network it had.

A panel that can't get back on its Wi-Fi restarts itself once, a minute into the outage. It never does that while you're connected to it from the app.

## The panel remembers up to five networks

Every network you set up is added to a list of up to five. Set the panel up on a phone hotspot for a tailgate, and it still knows your home network when it gets back. When it starts, it joins whichever saved network it can see, trying the last one that worked first.

The Device card on the device page lists the saved networks under **Wi-Fi networks**. **Connected** marks the one in use, and **Tried first** marks the one it tries first. **Forget** takes a network off the list.

<figure class="page-shot">

![Saved Wi-Fi networks](../../../assets/page/page-wifi-networks.png)

<figcaption>Saved Wi-Fi networks in the Device card</figcaption>
</figure>

[Reset Wi-Fi](/using/buttons-and-resets/#reset-wi-fi) keeps the saved networks. The panel restarts into setup for 15 minutes so you can give it a new network. While it's in setup, the panel takes a turn saying **Unplug it to / rejoin / saved Wi-Fi**. If you unplug it and plug it back in, or the 15 minutes run out, it goes back to the networks it already knows. Only [Factory reset](/using/buttons-and-resets/#factory-reset) clears the list, along with everything else. See [Wi-Fi](/using/wifi/) for more.

<figure class="panel-shot" data-panel="128x64">

![Unplug it to rejoin saved Wi-Fi](../../../assets/panel/unplug-rejoin-128x64.png)

<figcaption>In setup after Reset Wi-Fi, 128x64</figcaption>
</figure>
