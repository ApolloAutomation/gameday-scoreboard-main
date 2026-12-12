---
title: "Connect your panel to Wi-Fi"
description: "Put the panel on your Wi-Fi from the installer, from its own hotspot with an iPhone or Android phone, or from Home Assistant over Bluetooth, then open its device page."
sidebar:
  order: 3
  label: "Connect to Wi-Fi"
---

Once Apollo Automation Pulse is on the panel, it needs your Wi-Fi to get the scores. There are three ways to put it on, easiest first. You need your Wi-Fi name and password, and a phone or computer with a web browser. It takes a few minutes.

:::note[Still seeing WLED?]
A new Apollo M-1 comes with WLED. Install Apollo Automation Pulse on it first: see [Install Apollo Pulse on your M-1](/get-started/install-firmware/).
:::

## Use 2.4 GHz Wi-Fi

The panel only joins 2.4 GHz networks. Most routers and mesh systems use one name for both 2.4 and 5 GHz, and that works: the panel uses the 2.4 GHz part. If your router has separate names for 2.4 GHz and 5 GHz, pick the 2.4 GHz one. If your network isn't in the list, it may be 5 GHz only (turn on 2.4 GHz in your router's settings), or the panel may be too far from the router: move it closer for setup.

Use your main network, not a guest network. A guest network can let the panel join but keep your phone from reaching it afterwards.

Type the password carefully: capital letters count. With a wrong password the panel says **Can't join** after about 30 seconds, and you can give it the network again.

Some bar, hotel and dorm Wi-Fi lets the panel join and then wants a sign-in on a web page before anything else gets through. The panel can't sign in to those pages. On a network like that it says **Wi-Fi needs / sign-in / use home or / a hotspot** with a QR code that opens the panel's device page by its IP address. Set it up on a home network or a phone hotspot instead. [Reset Wi-Fi](/using/buttons-and-resets/#reset-wi-fi) puts it back into setup so you can: scan the QR code from a phone on the same Wi-Fi and tap **Reset Wi-Fi** in the Device card. Some of these networks keep devices from reaching each other, and then the page won't open; hold the button on the controller and let go between 10 and 20 seconds to reset Wi-Fi instead. The message goes away by itself once scores come through.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi needs a sign-in](../../../assets/panel/wifi-sign-in-128x64.png)

<figcaption>Wi-Fi needs a sign-in, 128x64. Drawn by the panel's software.</figcaption>
</figure>

## Put it on Wi-Fi from the installer

If you just installed the firmware from your browser, the installer offers to put the panel on your Wi-Fi as soon as the install finishes.

1. At **Installation complete!**, click **Next**.
2. Under **Configure Wi-Fi**, pick your network under **Network** and type its **Password**.
3. Click **Connect**. The panel says **JOINING** and your network's name.
4. When the installer says **Device connected to the network!**, click **Visit Device**. The panel's device page opens in a new tab. Bookmark it, then [pick your team](/get-started/pick-your-team/).

Closed the installer, or it never asked for Wi-Fi? That's fine. Power the panel as usual and use its hotspot, below. The step-by-step install is in [Install Apollo Pulse on your M-1](/get-started/install-firmware/).

## Use the panel's hotspot

When it starts, the panel shows its start-up screen: black, with **APOLLO PULSE** in light blue and Apollo, the Apollo Automation dog, beside the words, and **Starting** under them. The full name is Apollo Automation Pulse; the panel, its hotspot and the device page's browser tab shorten it to Apollo Pulse. On a single 64x64 panel, Apollo and the words take turns, about 4 seconds each.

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

A panel that isn't on Wi-Fi yet then shows **SETUP** and starts its own Wi-Fi hotspot, named **Apollo Pulse** plus six letters and numbers, like `Apollo Pulse 2f6a70`. The hotspot has no password. Your phone may say it isn't secure or has no internet. That's expected, and it only runs while the panel is being set up. Two panels in one house each get their own name. In the moment before the hotspot is up, it says **SETUP / Starting / hotspot**. Then a QR code appears, the hotspot's Wi-Fi code, with **SETUP / Scan to / join Wi-Fi**. The panel also takes a turn showing **Join Wi-Fi / Apollo Pulse** and its six characters, so you know which network is yours. On a single 64x64 panel the words and the QR code take turns: about 5 seconds of words, then 8 seconds of QR code.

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

Your phone's camera and browser are all you need, with no app to install.

### On an iPhone

1. Open the **Camera** and point it at the QR code on the panel. On a 64x64 panel, wait for the code's turn.
2. Tap the banner that appears, then **Join**. Or open **Settings → Wi-Fi** and tap the network named **Apollo Pulse** and your panel's six characters.
3. A setup page opens by itself. If it doesn't, open Safari and type `192.168.4.1` in the address bar.
4. Tap your Wi-Fi network in the list. Its name fills the **SSID** box. Type its password under **Password** and tap **Save**. A network that isn't listed can be typed into **SSID** by hand. Leave the **OTA Update** part at the bottom alone.
5. The panel says **JOINING** and your network's name. Once it's on, its hotspot switches off and the setup page closes by itself. If it stays open, close it.
6. Check that your iPhone is back on your home Wi-Fi in **Settings → Wi-Fi**, then scan the panel's new QR code to open the device page. Missed it? It comes back for 13 seconds every 3 minutes until you pick a team, or type the IP address the ticker shows after **Pick a team at**.

### On an Android phone

1. Open the camera, or the QR scanner in your quick settings, and point it at the QR code on the panel. On a 64x64 panel, wait for the code's turn.
2. Tap to join the network. Or open your Wi-Fi settings and tap the network named **Apollo Pulse** and your panel's six characters.
3. A setup page opens, or a notification asks you to sign in to the network: tap it. No page? Open your browser and type `192.168.4.1` in the address bar.
4. If the phone says the network has no internet, choose to stay connected. If the page still won't load, turn off mobile data for a minute while you set the panel up, then open `192.168.4.1` again. Turn mobile data back on afterwards.
5. Tap your Wi-Fi network in the list. Its name fills the **SSID** box. Type its password under **Password** and tap **Save**. A network that isn't listed can be typed into **SSID** by hand. Leave the **OTA Update** part at the bottom alone.
6. The panel says **JOINING** and your network's name. Once it's on, its hotspot switches off.
7. Check that your phone is back on your home Wi-Fi, not mobile data, then scan the panel's new QR code to open the device page. Missed it? It comes back for 13 seconds every 3 minutes until you pick a team, or type the IP address the ticker shows after **Pick a team at**.

### On a laptop

Join the network named **Apollo Pulse** and your panel's six characters from your Wi-Fi list. The setup page opens, or open `192.168.4.1` in a browser. Click your network in the list so its name fills the **SSID** box, type its password under **Password** and click **Save**. A network that isn't listed can be typed into **SSID** by hand. Leave the **OTA Update** part at the bottom alone.

While your phone or laptop is on the panel's hotspot, `192.168.4.1` shows the setup page, and so does the check for internet a phone makes as it joins, which is what makes the page open by itself. Open `192.168.4.1` rather than a site you know: most sites start with `https://`, and those show an error on the hotspot instead of the setup page. Still stuck? See [The setup page doesn't open](/help/troubleshooting/#the-setup-page-doesnt-open) and [My phone won't join the panel's hotspot](/help/troubleshooting/#my-phone-wont-join-the-panels-hotspot-or-the-qr-code-does-nothing).

While it joins, the panel says **JOINING** and the name of the network you picked. If it says **Can't join** after about 30 seconds, check the password, scan the QR code again and give it the network once more.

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

## Or set it up from Home Assistant over Bluetooth

If you run Home Assistant and it has Bluetooth, built in or through a Bluetooth proxy near the panel, it can put the panel on your Wi-Fi with no hotspot to join.

1. While the panel shows **SETUP**, open **Settings → Devices & services** in Home Assistant.
2. Under **Discovered**, **Improv via BLE** lists the panel. Click **Add** (or **Configure**).
3. Type your Wi-Fi network's name exactly as it appears, and its password, and submit.
4. The panel says **JOINING** and the network's name. Once it's on, Home Assistant finds it as a new **ESPHome** device, which you can add. See [Home Assistant](/using/home-assistant/).

Bluetooth setup is there while the panel shows **SETUP**, and about 30 seconds after it loses its Wi-Fi. With three or four panels it's off, so use the installer or the hotspot. See [Adding a network](/using/wifi/#adding-a-network).

## Open the device page

Once the panel is on your Wi-Fi, its own web page, the device page, holds every setting. Your phone or computer has to be on the same Wi-Fi. Any of these opens it:

- **The QR code on the panel.** Right after it joins, the panel shows a QR code that opens the device page by its IP address. Point your phone's camera at it and tap the link.
- **The IP address the panel shows.** Type it into a browser, like `192.168.1.50`. Until you pick a team, the ticker says **Pick a team at** and the address.
- **The panel's name.** Type `http://` and the name the panel shows, like `http://gameday-2f6a70.local`, with your panel's six characters. Type the `http://` too: without it, many phone browsers run a search instead. Some phones can't open `.local` names at all; use the IP address there.
- **Home Assistant.** Once the panel is added, **Visit** on its device page in Home Assistant opens the panel's device page.
- **The installer.** Right after the install, **Visit Device** opens it.

Lost the address? Hold the button on the controller for about 1.5 seconds and let go. The panel shows its full address and IP address for 20 seconds. More on the button in [Buttons and resets](/using/buttons-and-resets/).

<figure class="panel-shot" data-panel="128x64">

![The address shown while the button is pressed](../../../assets/panel/button-address-128x64.png)

<figcaption>The address after holding the button, 128x64</figcaption>
</figure>

Then [pick your team](/get-started/pick-your-team/).

If you run Home Assistant, it finds the panel as a new ESPHome device, and picking a team or a mode there sets the panel up too. Home Assistant lists it as **Apollo Automation Pulse** and its six characters, like `Apollo Automation Pulse 2f6a70`, so look for that name. You can rename it in Home Assistant. See [Home Assistant](/using/home-assistant/).

:::note[Bigger than one 64x64 panel?]
An Apollo M-1 starts set up for one 64x64 panel. On a 128x64 panel, or two to four panels, the setup screen shows twice side by side, or on only part of the board, until you change it. That's expected, and either QR code works. Once you're on the device page, open the **Setup** card, find **Matrix** and click the picture that matches your panels. The panel restarts with that layout. See [Panel sizes](/using/panel-sizes/).
:::

## What the panel shows once it's online

Right after it joins your Wi-Fi, the panel shows a QR code that opens its own device page, at its IP address, like `http://192.168.1.50`. On the 128x64 panel the name sits beside the code in two lines, **APOLLO / PULSE**, above **Scan to / pick your / team**. Once the panel is on Wi-Fi and not busy, a thin orange line under the name stands in for the green bar.

<figure class="panel-shot" data-panel="128x64">

![Code for the device page: scan to pick your team](../../../assets/panel/device-page-qr-128x64.png)

<figcaption>The code for the device page, 128x64. Scan the one on your panel, not this sample.</figcaption>
</figure>

After about 13 seconds the panel's address takes a 5 second turn: **Open gameday-2f6a70.local**, with your panel's own six characters. Type it into a browser with `http://` in front. The six characters are the same ones in the hotspot's name.

<figure class="panel-shot" data-panel="128x64">

![The device page's address](../../../assets/panel/device-page-address-128x64.png)

<figcaption>The address's turn, 128x64</figcaption>
</figure>

<figure class="page-shot phone">

![The device page on a phone](../../../assets/page/page-home-phone.png)

<figcaption>The device page on a phone. Team logos are left out here.</figcaption>
</figure>

A new panel keeps the QR code and the address up for 45 seconds, or until you pick a team. Missed it while your phone switched networks? Until you pick a team, the QR code comes back over the board for 13 seconds every 3 minutes. A panel that already has a team shows them once, for about 18 seconds, every time it starts. Then it says **Looking up scores** while the first scoreboard loads, for up to 10 seconds. If a game is live when a panel that already has a team joins Wi-Fi, the scoreboard comes up as soon as it's ready instead of waiting out the QR code.

<figure class="panel-shot" data-panel="128x64">

![Looking up scores](../../../assets/panel/looking-up-scores-128x64.png)

<figcaption>Looking up scores, 128x64</figcaption>
</figure>

Once the QR code and the address go, or straight away over a live game, the ticker starts with the panel's IP address and `.local` name for 30 seconds, like **IP 192.168.1.50 | gameday-2f6a70.local**. Both open the device page from a phone or computer on the same Wi-Fi; use the IP address if your phone won't open the `.local` one.

:::tip
To skip the QR code and the address when the panel starts, turn off **Show how to connect when the panel starts** in the Setup card on the device page. A panel that has a team then goes straight to the scoreboard, and the ticker doesn't start with the address. A new panel still shows the QR code, without the address, so you can pick one.
:::

## New router or Wi-Fi password

When the panel loses its Wi-Fi for more than about 10 seconds, it covers the score and says **Wi-Fi / lost / reconnecting**, with no QR code, while it tries to get back on. A shorter drop, like a mesh system moving the panel to another access point, never covers the score. If the router was only down, there's nothing to do: the panel rejoins by itself once it's back.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi lost, reconnecting](../../../assets/panel/wifi-lost-128x64.png)

<figcaption>Wi-Fi lost, 128x64</figcaption>
</figure>

For a new router or password, use the panel's **Apollo Pulse** hotspot. It comes up about 3 minutes after the panel loses Wi-Fi, after one restart along the way. Then the panel says **Wi-Fi / lost / scan to fix** with the hotspot's QR code, and takes turns showing the hotspot's name. Scan the code with your phone's camera, or join the hotspot as above, and give the panel the new network or password on the page that opens.

<figure class="panel-shot" data-panel="128x64">

![Wi-Fi lost, with the hotspot's join code](../../../assets/panel/wifi-lost-fix-128x64.png)

<figcaption>Wi-Fi lost, with the hotspot's code, 128x64</figcaption>
</figure>

A panel that can't get back on its Wi-Fi restarts itself once, a minute into the outage. It waits while Home Assistant is setting it up over Bluetooth.

After **Reset Wi-Fi** or **Factory reset** on the device page, the page's message tells you to join the panel's `Apollo Pulse 2f6a70` Wi-Fi, with your panel's six characters.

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
