# Changelog

Each release has a section here. The release workflow copies the section for
the tagged version into the GitHub release and into the firmware manifest, so
the device page shows it when an update is available. A tag without a
matching section fails the build.

Format: `## vX.Y.Z` heading, then short bullets written for the person who
owns the panel, not for the code.

The site renders this file to
https://apolloautomation.github.io/gameday-scoreboard-main/changelog/, newest first,
with a one-line summary for each release: the first sentence of the first
bullet, or a plain line between the heading and the bullets when a release
needs a better one. Panels link to their release's section there. It starts
at v2026.10.1, the first release from Apollo Automation.

## v2026.12.7

The NASCAR display shows cautions from NASCAR's own live timing, and the NASCAR winner's car does donuts in tire smoke.

- Under caution the NASCAR running order's band turns yellow with "Caution" and the lap, like "Caution L143", the cars on the track bunch up nose to tail behind the leader, and the ticker says "yellow flag". When the race goes green again the band does too, and a red flag turns it red with "Red flag". See [Cautions](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#what-it-shows).
- With **Animations** on, a yellow flag waves under **CAUTION** and the lap when a race goes under caution, the green flag waves when racing resumes, and NASCAR's own timing can play the red flag on a stoppage before ESPN says so. See [Animations](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#animations).
- ESPN doesn't send NASCAR's flag, so it comes from NASCAR's own live timing, with no account or key. The panel reads it, a few hundred bytes every 30 seconds, only while a race is on. See [How often it reads](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#how-often-it-reads).
- The caution has not yet been seen through a live race, so the first races may show some quirks.
- The NASCAR winner's car, seen from above, does donuts in tire smoke on the frontstretch, leaving rings of rubber, then confetti falls. F1's winner keeps its burnout.
- **Try it** in the NASCAR card adds **Yellow flag**, so it plays **New leader**, **Winner**, **Yellow flag**, **Green flag** and **Red flag**. See [The Golf and NASCAR cards](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/device-page/#the-golf-and-nascar-cards).
- Updating keeps your team, favorites and every other setting.

## v2026.12.6

A panel you switch off now stays off through a restart, an update or a crash.

- With **Panel on** off on the device page, or **Power** off in Home Assistant, the panel stays dark through a restart, an update (an overnight one included) or a crash, and keeps following your games. See [Turning the panel off and on](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/brightness-and-clock/#turning-the-panel-off-and-on).
- Plugging the panel in, or the power coming back after a cut, still turns it on.
- A panel that restarts into setup, after **Reset Wi-Fi** or with no saved network, turns on so you can see the setup screens. One that can't get back on your Wi-Fi within about 30 seconds of starting turns on so you can see the Wi-Fi and hotspot screens.
- Coming back from Pulse Arcade turns the panel on.
- A dark panel shows no address when it restarts. A changed address waits and shows the next time the panel starts lit; hold the button for about 2 seconds to see it now. See [The address can change](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/wifi/#the-address-can-change).
- The bedtime automation's second trigger is now only needed for a power cut in the night. See [Turn the panel off at bedtime and on in the morning](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/home-assistant/#turn-the-panel-off-at-bedtime-and-on-in-the-morning).
- The update that installs this version still turns a dark panel on once.
- Updating keeps your team, favorites and every other setting.

## v2026.12.5

Can it run DOOM? now starts from the panel's own device page too, with or without Home Assistant.

- On an Apollo M-1, the device page's **Device** card has a **Pulse Arcade** section with a **Start** button beside **Can it run DOOM?**, just above **Restart and reset**. See [From the device page](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/arcade/#from-the-device-page).
- **Start** asks you to confirm first, and shows the panel's address to note, since its `.local` name doesn't work while the arcade runs.
- It's the same start as the button in Home Assistant: the same download, about 5 MB the first time, and only one start at a time. If Home Assistant has already started the arcade, the page follows that start.
- Once the panel is in the arcade, the page says how to go back: hold **View** or **Share** on the controller for 2 seconds, or open the panel's `/arcade/back` address. The page comes back by itself when Pulse does.
- If an update is installing or just installed, or the download fails, the page says so and Pulse keeps running. See [Pressing the button does nothing](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/arcade/#pressing-the-button-does-nothing).
- The scoreboard75 firmware doesn't have the arcade, so its device page has no **Pulse Arcade** section.
- Updating keeps your team, favorites and every other setting.

## v2026.12.4

The panel can rotate through its displays by itself, Weather's pages draw the weather as moving scenes, and F1 and NASCAR draw the track with the cars going round.

- **Rotate displays**, under **On the panel** in Quick settings, moves the main board from one display to the next by itself, like Weather, then F1, then the Scoreboard. Each display has a tick and a time, from 15 seconds to 5 minutes, and every display starts ticked; one with nothing to show, like the Flight Tracker with no planes near, is skipped and rejoins once it has something. See [Rotate displays](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/device-page/#rotate-displays).
- A game you follow takes the panel from whichever display is up and keeps it through the final, then rotation picks up. Tapping a display holds it for 5 minutes, with **Resume now** to go on at once. The night hours and **Off or dim** still decide what shows.
- Home Assistant has the switch as **Rotate Displays**, and **Showing** says which display the main board shows, changing with each turn; picking one there puts it up. See [Home Assistant](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/home-assistant/).
- Weather's **Now** page draws the weather as a moving scene behind the temperature: the sky by the sun at your home, stars and the moon at night, your home's hills, mountains, city, coast or plains in their season, and drifting clouds, rain, snow, fog, wind and lightning. See [Weather](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/weather/#what-the-panel-shows).
- Weather's other pages are drawn anew: **Warning** has a moving band for the alert's hazard, like a storm, driving snow or a hot haze, over a stripe in its color; **Hours** draws a bar an hour colored from cold to hot under a temperature curve; **Days** lights each day's low to high on the week's range; and **Air quality** draws a sky hazier the worse the air over the colored scale.
- F1 and NASCAR draw the race's track beside the running order, with the leading cars going round it in their team or maker colors, under a band that lights up with the laps run, and a color bar on every row. F1's circuit card draws the track with a marker lapping it, its weather card the weather at the track, and its standings points bars. The **Animations** switch in the F1 and NASCAR cards turns the track off and brings back the full table. See [F1](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/f1/#during-a-session) and [Racing](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#the-nascar-display).
- F1's standings and last race show each team's logo on a chip in its color, and NASCAR's final and Following cards show each car's number badge, both downloaded from the series' own websites, with the team's letters or the car number in its color until they arrive. NASCAR's team and maker logos aren't shown, only the makers' colors.
- New racing celebrations: F1 plays lights out at the start, yellow, red and green flags, a new leader and the winner, and NASCAR adds green and red flags. **Try it** buttons in the F1 and NASCAR cards play each one now. See [F1 animations](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/f1/#animations) and [NASCAR animations](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#animations).
- Updating keeps your team, favorites and every other setting.

## v2026.12.3

Golf and NASCAR have displays of their own, with animations, and Creator Stats shows the counts of your own YouTube, Bluesky, Mastodon and GitHub accounts.

- Golf and NASCAR are displays of their own, like F1: a golf tour's leaderboard or NASCAR's running order on the main board, filling the panel, or in the second area, whatever team you follow. Your team stays as it is. See [Golf](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/golf/#the-golf-display) and [Racing](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/racing/#the-nascar-display).
- The device page has an **On the panel** row at the top of Quick settings, with a button for each display: **Scoreboard**, **F1**, **Stocks & Crypto**, **Flight Tracker**, **Weather**, **Golf**, **NASCAR** and **Creator Stats**. A tap puts it on the panel at once, from the Clock page too. See [On the panel](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/device-page/#on-the-panel).
- The **Golf** card picks the tour, and the **Golf** and **NASCAR** cards each follow up to four golfers or drivers, found by name, who show on the panel wherever they stand. The team chooser's **Golf** and **Racing** tabs point to these cards.
- Golf plays a short scene across the panel for a new leader, a birdie by a golfer you follow and the winner, and NASCAR for a new leader and the winner. Where the cards leave room, a small green with a waving flag or an oval with cars drafting round fills it.
- Each card has an **Animations** switch, on to start, and **Try it** buttons that play each scene now as a sample.
- Creator Stats shows up to six of your own YouTube, Bluesky, Mastodon and GitHub accounts, one at a time, with their subscribers, followers or stars, on the main board or in the second area. Add them in the **Creator Stats** card; a link copied from your browser works. See [Creator Stats](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/creator-stats/).
- Bluesky, Mastodon and GitHub need no account or key. YouTube needs a free key of your own from Google, and the card walks you through getting one. The panel reads the counts only while Creator Stats is up, and checks a new account once.
- Your YouTube key is kept on the panel. The device page shows only its last 4 characters, but the panel trusts your home network on purpose, with no password on its device page, so someone on your home network could get at the key. Use a key made only for the panel and limited to YouTube Data API v3. **Remove** deletes it from the panel. See [Privacy](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/creator-stats/#privacy).
- Updating keeps your team, favorites and every other setting.

## v2026.12.2

Can it run DOOM? On an Apollo M-1, yes: a button in Home Assistant starts Pulse Arcade.

- The Apollo M-1's firmware has a **Can it run DOOM?** button in Home Assistant, in the panel's Configuration card. It starts Pulse Arcade, a separate open-source firmware that plays the free Freedoom game on the panel. See [Can it run DOOM?](https://apolloautomation.github.io/gameday-scoreboard-main/docs/using/arcade/).
- The first press downloads the arcade, about 5 MB, checks it and restarts into it. That takes a minute or so. Later presses start it at once, until a firmware update reuses the space.
- Play with an Xbox Wireless Controller over Bluetooth: left stick moves, right stick turns, right trigger fires. Pair it each time the arcade starts.
- To go back to the scoreboard, hold the controller's **View** button for 2 seconds, or unplug the panel and plug it back in. The arcade also goes back by itself after 10 minutes untouched. Your settings stay as they were.
- The button won't start the arcade while an update is installing or just after one.
- DOOM is a trademark of id Software. Pulse Arcade is not affiliated with or endorsed by id Software or ZeniMax, and ships Freedoom's game data.

## v2026.12.1

The panel's setup and address screens are simpler: numbered steps, a smaller code that opens the page, and the panel's address after every restart.

- Setting up is two numbered steps on the panel: **1 Join Wi-Fi**, with the hotspot's name, like `Apollo Pulse 2f6a70`, then **2 Open 192.168.4.1** or scan the code. A single 64x64 panel shows it all on one still card instead of taking turns.
- The Wi-Fi lost and can't-join screens show the same two steps once the panel's hotspot is up.
- The code on the panel is smaller, with a wide dark border, and holds only the page's address. Scanning it opens the setup page or the device page. It no longer joins the hotspot for you, so join `Apollo Pulse 2f6a70` from your phone's Wi-Fi list first.
- Once the panel is on your Wi-Fi it says **To control it, open** and its address, like `192.168.1.50`, with a code for the same page. A panel with no team yet says **To set it up, open**. The `gameday-2f6a70.local` name only shows where a whole line holds it.
- The panel shows that address for 15 seconds every time it starts, then in the ticker for 30 more. A new panel keeps it up until you pick a team, for up to 45 seconds. During a live game the scoreboard comes straight up and the address is in the ticker.
- **Show the address when the panel starts**, in the Setup card, turns it off for a panel with a team.
- Your router can give the panel a new address. If it changed since the last start, the panel shows the address once even with that switch off. The Device card explains how to keep it the same.
- Holding the button for about 2 seconds shows the same address screen, for 20 seconds.
- The words on these screens are dimmer than the code, so the code stands out.
- While the setup or can't-join screen, or the address after a restart or a button hold, is up, the panel turns its brightness up so a phone's camera reads the code. Night hours, idle dimming and the heat and power protection still win. The Wi-Fi lost and sign-in screens keep your brightness.
- The second area's **Shows** choice for your team's game is called **Scoreboard**.
- Updating keeps your team, favorites and every other setting.

## v2026.12.0

The scoreboard is now called Apollo Automation Pulse: Home Assistant and the device page show the new name, and the docs have a step-by-step install guide for the M-1 and pictures of the panel's screens.

- Home Assistant renames the device from `Game Day Scoreboard 2f6a70` to `Apollo Automation Pulse 2f6a70`, with your panel's six characters, unless you renamed it yourself. Its entity ids stay the same, so your automations and dashboards keep working.
- The device page's heading says **Apollo Automation Pulse**. The panel's own screens, its setup hotspot and the browser tab keep the shorter **Apollo Pulse**. The link to the project on GitHub at the foot of the device page now says **Source code**.
- The panel's address is still `gameday-2f6a70.local`, with your panel's six characters, and it updates the same way.
- The heat and power warnings have new icons that stay readable over any team color.
- The docs have a step-by-step guide for installing on an M-1 that comes with WLED, with its own troubleshooting and questions, a guide to connecting the panel to Wi-Fi, including over Bluetooth from Home Assistant, and a guide for going back to WLED. The installer pages have a **Need help?** link.
- The docs show pictures and short clips of the panel's screens and the device page, drawn by the panel's own software.
- On a panel in a bar, the device page no longer shows the **Something wrong?** button. The bar note stays.
- Updating keeps your team, favorites and every other setting.

## v2026.11.15

During a game the ticker stops repeating what the board already shows, and adds the game leaders, the chance to win and other live scores.

- On a board 128 wide or more, football's ticker says only where the ball is, like **Ball on UK 40**, instead of the down and distance that already has its own row. Baseball's leaves off the count and outs drawn beside the bases, and basketball's leaves off the playoff series. A single 64x64 panel, and a second area one panel wide, keep the whole line.
- Every live game's ticker goes on with the game's name, a playoff series, the venue and the TV channel, so it has more to scroll, like **Ball on UK 40 | Kroger Field | ESPN2**.
- **Game leaders**, new in the Ticker card: the game's top stat lines during play, like **ALLEN 5/12, 43 YDS, 1 INT** in football or **EDWARDS 19 PTS** in basketball, with baseball and hockey too. A favorite player who leads is shown once, in the leaders' place.
- **Live odds**, new in the Ticker card: ESPN's chance to win during play in football, basketball and baseball, like **BUF 69% to win**, and soccer's live line and over/under.
- **Other scores**, new in the Ticker card: up to four other live games in the same league, like **Scores: KC 14 LV 10 | BUF 7 MIA 3**, from the games the panel already follows for big plays. They're left out while the second area's Live games already scrolls them.
- All three switches start on, and Home Assistant has them as **Ticker Game Leaders**, **Ticker Live Odds** and **Ticker Other Scores**.
- A Flight Tracker card for a plane with no airline, like a private plane, no longer shows its type twice.

## v2026.11.14

During a game, the ticker shows the venue and TV channel instead of repeating the clock, so on two rows of two the top half's ticker scrolls like the bottom half's.

- During a basketball or hockey game with **Last play** off, or a football game with **Down and distance** and **Last play** both off, the ticker shows the game's name, a playoff series, the venue and the TV channel, like **Hilton Coliseum | NBA TV**, instead of the same clock that's already on the board.
- On two rows of two with a second game in the bottom half, the top half's ticker now scrolls too, so it no longer looks like part of the scoreboard.
- Updating keeps your team, favorites and every other setting.

## v2026.11.13

The Flight Tracker draws each plane over a scene of sky and land that follows the time of day and the weather at your home, and the card's two route lines always match.

- Every plane and helicopter on a Flight Tracker card flies over a small landscape under a sky colored for the time of day at your home: blue at midday, purple, red and gold toward sunset, rose and peach at sunrise, and dark blue with the moon and stars at night.
- The scene follows Weather when it's set up: thin clouds lit by a low sun, a grey overcast, rain, snow or fog.
- The scenery is one of five, picked from your home's location: rolling hills, mountains, a city skyline, a coast or plains. It slides slowly past under the plane.
- The plane keeps its size, its motion and its airline's color on the tail.
- The panel no longer shows photos of planes, which often came in cropped or hard to make out, and no longer asks Planespotters.net for anything. The device page's Flight Tracker card still shows the photo.
- On a card 128 wide or more, the two route lines always take the same form: **Louisville (SDF)** and **to Chicago (ORD)**, or **Los Angeles** and **to Tokyo** when the codes don't fit. A line no longer shows a code while the other shows a city.
- A city shows whenever it fits its line: a long second line leaves off its **to**, like **Atlanta** and **Fort Lauderdale**, before it falls to a code.
- The route lines keep a clear row between them and above the aircraft type, so their letters never run together.
- Updating keeps your team, favorites and every other setting.

## v2026.11.12

The Flight Tracker names each airport the way the ticker does, like Louisville (SDF) to Chicago O'Hare (ORD), and the docs are now online with the project's site.

- On a Flight Tracker card 128 wide or more, the route takes two lines, like **Louisville (SDF)** and **to Chicago (ORD)**, with the airport's own name after the city where there's room, like **to Chicago O'Hare (ORD)**. A line too long for its room leaves off the airport's name, then the place, keeping the code, and never cuts a word. When both ends are in the same city, each line names its airport, like **Boeing Field (BFI)** and **to Sea-Tac (SEA)**. A 64x64 card keeps the codes.
- The ticker names the places in full, like **Louisville (SDF) to Chicago O'Hare (ORD)**.
- The names come from about 4,000 airports built into the panel, so they need no internet. An airport that changed its code, like West Palm Beach (PBI, now DJT), is found by either.
- The plane's picture beside the route is a little narrower, with a gap so its sky never touches the words. When a big jet's own picture would cost a name, the card draws a smaller airliner, and the type line still names the plane.
- On the full-screen card, the flight number sits after the airline's name, or with a clear gap after the route.
- The docs are online at https://apolloautomation.github.io/gameday-scoreboard-main/docs/, and the device page has a **Help** link at its foot that opens them.
- Updating keeps your team, favorites and every other setting.

## v2026.11.11

The panel is now called Apollo Pulse, with Apollo the dog on its start-up and setup screens, and on three or four panels in a row the second area's ticker holds still beside the board's so the two read apart.

- The panel is now called Apollo Pulse. Its start-up, loading and setup screens are black, with **APOLLO PULSE** in light blue and Apollo, the Apollo Automation dog, beside the words, a green bar under the name while the panel is busy, and a thin orange line once it's on Wi-Fi and not busy. On a single 64x64 panel Apollo and the words take turns. Where a QR code is up, it takes Apollo's place.
- The setup hotspot is named **Apollo Pulse** plus the panel's six letters and numbers, like `Apollo Pulse 2f6a70`, and the panel's **Join Wi-Fi** turn says that name. The device page's heading and browser tab say Apollo Pulse, with the panel's six characters in the tab, and its messages after **Reset Wi-Fi** or **Factory reset** name the new hotspot.
- While an update installs on three or four panels in a row or two rows of two, Apollo sits beside or above **Updating** and **Keep it plugged in**.
- Nothing else changes with the name: the panel's address is still `gameday-xxxxxx.local`, with its six characters, it keeps every setting and updates the same way, and Home Assistant still lists it as Game Day Scoreboard.
- On three or four panels in a row with a second area, the board's ticker stops a few dots short of it, behind a dim divider, and the second area's ticker holds still, showing one item at a time in small letters every few seconds. Its words are in a softer, tinted color than the board's white, behind a small mark for what it shows: a plane, a cloud, a rising chart, a checkered flag, a team's abbreviation or a ball. A long item is split over a few turns, keeping a team and its score or a number and its unit together, with three dots on each later turn. Bets and player props keep their colors. Under the area's clock it scrolls as before and the board's ticker runs the full width.
- On three or four panels in a row, **Large** text no longer makes a game's ticker in the second area bigger; on two rows of two it still does.
- The help site and the What's new page now say Apollo Pulse.
- Updating keeps your team, favorites and every other setting.

## v2026.11.10

Weather's radar shows nearby towns, state lines, coastlines and highways, the Flight Tracker gets a radar of the planes around home on bigger setups, and it always has a plane to show.

- Weather's radar can show landmarks under the rain: nearby towns and cities with their names, state and province lines, coastlines and, on maps 128 wide or more, highways. They're dim, so they never look like rain. The town your home is in is named beside the white dot, and the ring now stays on top of the rain. Until the first frame comes in, **Loading radar** sits at the bottom left, clear of the towns.
- The landmarks come from Natural Earth and GeoNames, worldwide, and your browser reads them from this project's site when you set the home on the device page, usually in under a second. For a home set before this release, tap **Add landmarks** under the home in the Flight Tracker or Weather card. Your browser asks for the same files as every other home in the same 4-degree square, about 440 km across, so only that square leaves it, never your home, and the panel itself never contacts a map service.
- On four panels in a row, and on two rows of two with **Full screen** on, the Flight Tracker keeps the nearest plane's card on one half and shows a radar of the planes around home on the other, over the same landmarks, taking turns with the nearby list. The plane on the card is yellow on the radar, the nearest one has its callsign, and the others carry their number from the list. On two rows of two this takes the place of the tall full-screen card and list.
- The Flight Tracker is never empty. When no plane is within your **Within** distance, it looks farther, up to 250 miles (400 km), and shows the nearest planes it finds, with their distances in yellow and the ticker saying how far the nearest one is. As soon as a plane is inside your distance again, it goes back to normal. With nothing at all out to 250 miles, it shows a calm sky and **No planes nearby right now**.
- When the card shows the plane's picture rather than a photo, the picture moves in a small sky of its own: the plane rides a slow wave up and down, a rotor or propellers turn, a jet leaves a contrail, and clouds, birds, the sun or the moon and stars follow Weather's forecast and the time of day. It holds still in night hours and with **Off or dim**. Notes like **Looking for planes** show the same sky above their words.
- On a card 128 wide or more, an airline's name too long for its room is left off instead of cut, and a plane whose type isn't known shows its registration, like **N123AB**. On three panels in a row, a plane alone nearby has **No others** beside it.
- The panel's small letters now include the degree sign and accented letters, so names like Montréal show whole.
- Updating keeps your team, favorites and every other setting.

## v2026.11.9

NFL halftime no longer reads "4th", Weather's forecast loads again, the board shows when a game starts instead of 0-0, and a new panel says when it's joining your Wi-Fi.

- An NFL board could show "4th" during halftime once the second half's kickoff came in. It now shows Halftime through the break, then "3rd" with the new drive's down and distance.
- Weather's forecast, which stopped loading in v2026.11.8, loads again.
- Before a game the board leaves out the 0-0 and shows the day, like "Sun" or "Tomorrow", with the start time, like "4:25 PM", where the score and clock go, on every layout and on the device page's board. With My team today as the idle display, the countdown takes the start time's place. On a single 64x64 panel a ranked team's rank shows in the ticker's matchup before the game.
- A new panel joining Wi-Fi from the hotspot's setup page or the installer says JOINING and the network's name instead of Wi-Fi lost. If it isn't on after about 30 seconds, it says Can't join with the hotspot's QR code, so a mistyped password is easy to fix.
- The install page asks which controller you have, Apollo M-1 (one 64x64 panel or 128x64) or scoreboard75, before it shows Install, so an M-1 gets its own firmware.
- When an update is out, a bar at the top of the device page says so, with Install and Later, so you don't have to scroll to the Device card. While an update installs, the panel says Updating and Keep it plugged in.
- On the device page, the Field view's Try it shows your football game's own field while it's on, or a sample marked SAMPLE between made-up HOME and AWAY teams, and Play animations' Try it says SAMPLE in place of your team's score.
- The panel takes a firmware file at its /update address only while its setup hotspot is up, not on your home Wi-Fi, so a web page opened at home can't install firmware on it. Install on the device page works as before.
- Redrawing the board uses less of the panel's working memory, leaving more room to spare against a rare restart.
- Updating keeps your team, favorites and every other setting.

## v2026.11.8

Panels set to British Columbia, Alberta or Manitoba time show the right clock again, an update that doesn't install now says so, and the device page keeps one connection to the panel and reads better on a phone.

- Panels in British Columbia, Alberta and Manitoba have run an hour slow since 1 November, when those provinces stopped turning their clocks back. The timezone list now has Canada Pacific, Canada Mountain, Canada Central and Canada Eastern. A panel there that follows your browser picks the right clock once its device page is opened; for a zone picked by hand, pick the Canadian one in the Setup card.
- On a Canadian zone, Weather, F1 and the Flight Tracker use Celsius, km/h and kilometers.
- An update that doesn't install now says so: the device page tells you as soon as the panel answers and brings Install back, and the next try takes the newest version. Before, an update offered just before a newer one came out could fail without a word.
- With Install updates automatically on, a new release waits a night before the panel installs it on its own, so there's time to pull one with a problem. Install still installs it right away.
- Right after you turn Follow beta on or off, the Firmware box checks the new list before it offers Install, so an update from the list you left can't be installed by mistake.
- The device page keeps one connection to the panel instead of two, so more phones and computers can have it open at once, reconnects by itself when the connection drops, and no longer loads a script from ESPHome's site. Each visit also downloads about 10 KB less from the panel.
- On the device page, dark team colors show lighter on the board, the team chooser opens at once even when ESPN is slow, the layout fits a phone, tapping a switch's words flips it, and Try it says what each button does, with Return and Extra point added to Play animations. Weather shows in the idle line, Data used and Diagnostics.
- The Field view keeps the ball after a kickoff or punt return, and Weather's ticker says the chance of snow on a snowy day instead of rain.
- A panel on a Wi-Fi network with a sign-in page no longer slowly runs out of memory, and a few rare stalls are fixed, like a panel restarting partway through an install on a slow network.
- Updating keeps your team, favorites and every other setting.

## v2026.11.7

Player props can be entered the way sportsbooks write them, as N+, like 3+ threes or 75+ rushing yards.

- Player props get a new pick, N+ (at least), first in the Bets card's Pick menu and picked for a new prop. Type the number from the bet, like 3 for 3+ threes or 75 for 75+ rushing yards, instead of turning it into an over. The panel shows it as THOMAS 3+ 3PM, then ON TRACK or OFF TRACK, HIT as soon as the player reaches the number, and WON or LOST after the final. It never pushes.
- Over, under and anytime props work as before, and the props you saved stay put.
- Updating keeps your team, favorites and every other setting.

## v2026.11.6

The panel can show the weather at home with an animated radar and the National Weather Service's warnings, a football game can show as a field with the ball and the line to gain, and F1, Stocks & Crypto, the Flight Tracker and Weather can fill the whole panel.

- Weather, a new display under Showing in the Panel card and under Shows for the second area: the weather at the home you set for the Flight Tracker, page by page. Now, the next hours and the next days, an animated radar of the last hour, the air quality on the US Air Quality Index and, in the US, the National Weather Service's warnings, watches and advisories in their colors. A new Weather card on the device page sets it up, and setting or clearing the home in either card changes both.
- The forecast comes from Open-Meteo, with MET Norway as the backup, and the radar from RainViewer, with Iowa State University's NEXRAD radar as the backup in the US. None needs a sign-up or a key, and each service gets your home rounded to about a kilometer, never the exact spot.
- Weather warnings in the ticker, a switch in the Weather card, puts the National Weather Service's warnings and watches for your home at the front of the ticker in red or orange, whatever the panel shows. It starts off. With Weather on the main board and the idle display on Off or dim, a warning or a watch lights the panel.
- Field view: a new Game board setting in the Panel card, Field View in Home Assistant, shows a football game in progress as a field instead of the scoreboard: the ball where ESPN spots it, the line of scrimmage, the line to gain, the red zone and the drive, with the scores and the clock above it and the down and distance under it. At halftime and before overtime the line score takes the field's place. Its ticker has the game's leaders, the drive so far and the chance to win. It starts on Scoreboard, and Try it shows a sample field for 15 seconds.
- Game details, a new switch for the second area on two rows of two and three or four panels in a row, shows your football game's field beside the scoreboard, with the drive and the chance to win, in place of the clock, the date or today's scores. It starts off.
- Full screen, a new switch under Shows, lets F1, Stocks & Crypto, the Flight Tracker or Weather fill the whole panel instead of sharing it with the second area. On two rows of two each gets a 128x128 layout: the plane's photo across the panel, or its picture two or three times as big, with the airline's logo 32 LEDs square; bigger market rows and a bigger chart; F1's top ten; and bigger weather pages. On three or four panels in a row the display fills the row. It starts off.
- Updating keeps your team, favorites and every other setting.

## v2026.11.5

Touchdowns, kicks, home runs and goals play a short pixel-art animation before their splash, the Flight Tracker shows each plane's airline logo, its shape and a real photo of it, and Stocks & Crypto shows the charted symbol's logo big.

- Play animations: before a touchdown's, a field goal's, an extra point's, a two-point conversion's, a home run's or a goal's splash, the panel plays the score across the whole setup in pixel art, in the scoring team's colors: the pass into the end zone, the run in, the return the length of the field, the kick through the uprights, the dive over the pile, the ball over the outfield wall, or the shot into a soccer or hockey net and a long GOOOAAALLL. A missed or blocked kick, a failed try and a safety play nothing.
- A caption across the top of each animation says what happened, like CHASE 30 YD TD PASS, 47 YD FG or 2-RUN HOME RUN, with the team's new score and the points in gold under it.
- A Play animations switch, the first in the Celebrations card and in Home Assistant, turns them off. It starts on. Its Try it buttons play each one on the panel now, in your team's colors.
- The Flight Tracker's card shows the airline's logo and a picture of the plane from the side, bigger for bigger planes, facing the way it flies, with its tail in the airline's color. The logos come from Google Flights and FlightAware, with no sign-up or key, and the airline's code shows until one comes in.
- On a Flight Tracker card 128 wide or more, a real photo of that very plane from Planespotters.net takes the picture's place once it loads, and the ticker credits the photographer. The device page's Flight Tracker card shows the photo too, with the photographer's name and a link to it.
- Stocks & Crypto puts a blue bar behind the charted symbol's row and shows its logo big, 24 LEDs square, beside the chart, with the symbol in its place until the logo comes in. The rows under the chart are three to a page to make room. Coin logos come from the cryptocurrency-icons set first, since its colored coins show better on the panel.
- A big team logo, like Lehigh Valley's or Tulsa's, no longer freezes the panel for about two seconds while it loads.
- Updating keeps your team, favorites and every other setting.

## v2026.11.4

Your team's logo can fill the board before and after the game, Stocks & Crypto shows a logo on each row, and the panel keeps up to 16 favorite players and 16 player props.

- Team logo, a new choice under Idle display in Quick settings: your team's logo, big, with its name in its colors and its next game, a countdown on game day, or the last result. In Favorite teams it's the favorite that plays next. The game takes the panel when it starts, and the night hours show the clock in its place.
- Stocks & Crypto starts each row with a small logo of the company, fund or coin where the board has room for it: on one panel, when every symbol you listed is four letters or fewer. Dark logos are lightened so they show on the black panel. Indexes have no logo. The logos come from Parqet, companiesmarketcap.com and Financial Modeling Prep for stocks and funds, and from Parqet, the cryptocurrency-icons set and CoinCap for coins, each a backup for the one before, with no sign-up or key.
- Up to 16 favorite players and 16 player props, up from eight each. Bets stay at eight. The players and props you saved before the update stay put.
- On a phone, the Bets card's player list fits the screen: the Team, Player and Line controls drop under their labels when they don't fit beside them.
- The device page says "the start of the game" where it said kickoff, since not every sport kicks off.
- Updating keeps your team, favorites and every other setting.

## v2026.11.3

The panel can show F1, stocks and crypto, or the planes overhead in place of Game Day, follow player props like a bet, and scroll bets and props in color.

- Three new displays: F1, Stocks & Crypto and Flight Tracker. Pick one under Showing in the Panel card to put it on the board in place of the scoreboard, or under Shows for the second area on two rows of two, three wide and four wide. While the board shows another display, the second area can show Game Day. None needs a sign-up or a key. Stocks & Crypto and the Flight Tracker switch to a backup source on their own when their usual one is out, and so do F1's schedule and weather; F1's running order waits for ESPN.
- F1: the running order during a session, with the lap and the gaps. Between sessions, the weekend's sessions with a countdown, the circuit's outline and facts, the weather there, both championships and the last race. From ESPN, Jolpica and Open-Meteo, with ESPN's calendar and MET Norway as backups.
- Stocks & Crypto: up to eight symbols, set in the new Stocks & Crypto card, each with its price and the day's change in green or red, a chart of the day and a ticker. Prices come from Yahoo Finance, and from Kraken and Nasdaq while Yahoo Finance is out. Behind the night hours' clock it keeps checking, so it comes back when a market opens.
- Flight Tracker: set a home by town, ZIP code or latitude and longitude in the new Flight Tracker card, and the panel shows the nearest plane's flight, airline, route, type, altitude, speed and distance, with a list of the nearest, in turn or side by side on a wide board. From Flightradar24's feed, with adsb.fi and adsb.lol as backups, and your own ADS-B receiver first if you have one.
- Player props: in the Bets card, bet over or under a line on a player's stat, or a yes prop like an anytime touchdown, in football, basketball, baseball, hockey and soccer. The ticker says ON TRACK, OFF TRACK, HIT or NOT YET during the game, then WON, LOST, PUSH or VOID. While the game is on, the panel reads its box score about once a minute, except in soccer, which needs no extra read.
- Bets and props scroll on the panel in their device page colors: green while covering or on track and after a win, red while not and after a loss, and gold for a push, a void or NOT YET.
- Updating keeps your team, favorites and every other setting. The panel stays on Game Day until you pick another display.

## v2026.11.2

Panels no longer restart after a few hours on a busy day.

- Team logos take far less memory, so a panel following several leagues with Today's scores, or rotating through many live games, no longer runs out of memory and restarts after a few hours. Logos still come up with the score.
- Updating keeps your team, favorites and every other setting.

## v2026.11.1

The second area's games come up with their logos, Large clock size reaches the game clock and the Clock page, and splashes stay up longer with room around their words.

- The second area shows a new game with its logos in place, instead of the score first and the logos a few seconds later. It keeps the card before up while they download, for up to about 3.5 seconds, and a logo still missing after that shows as a small badge with the team's abbreviation until it comes in. Rotating live games puts a live game up as soon as you pick it, and goes on to the next one when a game ends.
- Clock size Large now also makes the scoreboard's game clock bigger, like 5:21 3rd, Halftime or Top 5th, wherever it fits without touching the logos, records or scores, and makes the Clock page's time and date as big as fits.
- A splash stays up about 7 seconds instead of 4. Its words keep at least 2 pixels from the logo and the points, and the fireworks on a team's splash go off around and above the logo, clear of the words where there's room, with the points on black while they run. A touchdown's or a win's splash in the second area gets fireworks too when the board isn't showing its own.
- On two rows of two, the bottom half waits under the board's full-screen splash and then gets its whole turn, and a splash of its own that came meanwhile shows after it.
- Updating keeps your team, favorites and every other setting.

## v2026.11.0

Big plays get their own celebrations and can bring the board to another game, and the panel can follow one game, show ranks, track your bets and favorite players, follow minor league baseball and hockey, and drive three or four panels with a second area beside the board.

- More big plays get a celebration, each with its own switch in the Celebrations card. Football: touchdowns, field goals, extra points, 2-point conversions, safeties, interceptions and fumble recoveries. Baseball: runs, home runs, grand slams and walk-offs. Hockey: goals. Soccer: goals, penalty goals and red cards. Basketball, which still doesn't splash every basket: late lead changes, buzzer beaters, overtime, and the final when your team didn't win. In Live games, Favorite teams only keeps them to games with your team or a favorite.
- A score's or a big play's splash shows the team's logo, and a score shows the points it gained, like +6 for a touchdown or +2 RUNS for a two-run home run. The logo says whose play it was, so the other side's splash no longer starts with its abbreviation. While a logo is still downloading, the team's abbreviation on a badge in its colors stands in.
- Switch to big plays in other games: about every 45 seconds the panel checks other live games, every other game in Live games' leagues or your favorites' games in My team and Favorite teams, and switches to one for its big play. It stays a minute, or the time you set under Stay on a big play (30 seconds to 5 minutes), then goes back. Your team's live game gives way only to a favorite's big play, and only with Switch from my team on. Golf, racing, minor league baseball, AHL and ECHL games and soccer cup matches aren't checked.
- Follow this game keeps the game on the board in Live games or Favorite teams until it ends, instead of moving on, and stops the checks of other games while it's on (the second area's rotating live games keep theirs). Its switch is in the device page's new Quick settings card while there's a game to follow.
- Favorite players: pick up to eight from their team's roster on the device page. While one leads a category in the game on the board, in football, basketball or baseball, the ticker shows their stat line, like ALLEN 21/34, 241 YDS, 2 TD, and when one scores, the celebration names them, like ALLEN TOUCHDOWN. Basketball names a player only for a late lead change or a buzzer beater, and hockey only when ESPN's words for the goal name your favorite.
- Bets: type up to eight bets you've placed into the new Bets card, a point spread, a total or a moneyline. Before the game the ticker shows the bet, during it COVERING, NOT COVERING or PUSH, and after the final WON, LOST or PUSH until midnight. The panel follows bets only on games it's already showing, and never connects to a sportsbook.
- Ranks and standings: a ranked college football or men's college basketball team shows ESPN's rank, like #5 OSU, in the ticker, on the board where it fits and on the device page. Standing next to pro teams, in the Panel card, shows your pro team's record (where every panel starts), its playoff seed or its place in its division, conference or league.
- The idle display picks what the panel shows while none of your games is on: the next game (as before), a clock, today's scores, your team's game today with a countdown to the start, or off or dim. Night hours, in the Panel card, set a start, an end and a brightness for the night, when the panel shows the idle display with the clock in place of the next game and the scores. A game you follow still shows, at the night brightness.
- Minor league baseball: follow any of the 120 Triple-A, Double-A, High-A and Single-A teams from the new MiLB tab, with scores from MLB's stats service. Runs and walk-offs celebrate, and in a doubleheader's seven-inning games a walk-off counts from the 7th. MLB's minor league scores don't say how a run scored, so a home run shows as runs. These teams aren't in Home Assistant's Team list; pick them on the device page.
- AHL and ECHL hockey: follow any of their 62 teams from the new AHL and ECHL tabs, with scores from HockeyTech, the leagues' own stats service. They get the NHL's board and goal celebrations. On now doesn't list their games, and favorite players and big plays in other games stay with the leagues ESPN carries.
- The Device card's data row is now Data used and counts what the panel downloads from MLB and HockeyTech as well as ESPN, and Diagnostics show the last MLB and HockeyTech reads. When one of them is out, a team whose scores come from it says Can't reach MLB or Can't reach HockeyTech, and your other teams and leagues keep updating.
- Three or four 64x64 panels in a row, or four in two rows of two, run the same firmware: pick Three wide, Four wide or Two rows of two in the Setup card. For two rows of two, How the rows are mounted covers a bottom row folded under (where a new panel starts), all upright, or a top row upside down. Use a power supply rated for all the panels.
- A second area on those layouts: the bottom half, the right two panels or the right panel can show the clock and date, today's scores, a second team's game or rotating live games, with its own ticker and its own celebrations. Pick it under Shows in Quick settings. Two rows of two starts on the clock and date, and three and four wide start with the board filling the row.
- Clock size and Text size, in the Panel card, make the clock's digits and the ticker's letters bigger, with no restart.
- Live games' Switch every and Favorite teams' Alternate can now be 30 seconds. A Live games turn starts once the panel has the game's score, and time spent on another game's big play doesn't count against it. In Live games, 30 seconds uses about twice the data of 1 minute.
- A football board no longer sticks on Halftime after the third quarter starts. ESPN's status can still say halftime then, so the panel goes by the plays: the clock and the down and distance come back with the second half's first play, and a late first-half play never ends halftime early. The clock comes back as soon as ESPN says a quarter has started, and a hockey clock as soon as the next period starts, instead of showing End of 1st for a while.
- Football's timeout pips no longer drop to 0 when ESPN leaves the counts out. They keep the last count from the same half, start at three for each half, and hide when the panel can't know the count.
- The football ticker says RED ZONE before the down and distance when the team with the ball is inside the 20. It leaves out extra-point tries, the moments after a score and halftime, which ESPN also marks as the red zone.
- On the panel's hotspot, 192.168.4.1 and the check for internet a phone makes as it joins open the setup page on every panel, so the page opens by itself after a Reset Wi-Fi or a lost Wi-Fi too. Before, a panel that had been on Wi-Fi could open the device page there, which has no place to enter a network.
- After the panel joins Wi-Fi, its IP address and .local name lead the ticker for 30 seconds. When a game is live as a panel that has a team joins, the scoreboard comes straight up, with the address in the ticker only.
- The device page is simpler: a Quick settings card under the board holds Panel on, Brightness, Follow this game, the idle display and the second area, and the other cards fold, with your browser remembering which ones you opened. The Device card opens by itself when an update is out, and Reboot, Reset Wi-Fi and Factory reset sit together at its bottom.
- The panel keeps much more of its memory free, and when its fast memory runs short it uses its larger memory instead of restarting, so it's steadier on busy game days.
- Updating keeps your team, favorites and every other setting. The new celebrations and Switch to big plays in other games start on. Every other new setting starts off or where the panel already was, like the idle display on Next game and the standing on Record.
- Switch to big plays in other games is on after the update, and it uses more data: in Live games up to about 20 MB an hour on an NFL Sunday, and 1 to 1.5 MB an hour for each favorite's game in My team and Favorite teams. If your internet plan has a cap, turn it off in the Celebrations card. The second area's rotating live games still check other games, to rotate them.
- With three or four panels, Bluetooth setup is off to leave the panels the memory they need. Set those panels up through the hotspot's QR code. One or two panels work as before.
- The firmware is about 160 KB bigger, to hold all of this: about 2.5 MB, in the 7.75 MB the panel keeps for it. It still installs over Wi-Fi like any update, and an update that doesn't take leaves the panel on the version it had.

## v2026.10.2

Golf and racing join the sports the panel follows, and setting up a panel takes only a phone's camera and a browser.

- Follow golf's PGA Tour or LPGA Tour like a team, from the new Golf tab on the device page or Home Assistant's Team list. During a tournament the board shows the round and the top six with their place, name and score to par, and the holes played on a 128x64 display. At the final the winner's name turns gold and fills the screen with fireworks. Between tournaments the board shows the next event and its days, and between seasons the clock.
- Follow Formula 1 or the NASCAR Cup Series the same way, from the new Racing tab. The board shows the race weekend's next session and when it starts, then the order of the session on track or the latest one, with car numbers and gaps on a 128x64 display. The race's winner gets the gold name and the fireworks, between race weekends the board shows the next race, and between seasons the clock. ESPN has no 2027 schedule for either series yet, so until it does, the clock's ticker says there's no upcoming race.
- Setting up a panel needs only your phone's camera and a browser, no app. While the panel is off Wi-Fi and its hotspot is up, its QR code joins that hotspot: the panel says SETUP and "Scan to join Wi-Fi", any iPhone or Android camera offers to join, and a setup page opens to pick your network. Once the panel is on your Wi-Fi, the QR code opens its device page, so you can pick your team from a phone on the same Wi-Fi.
- The QR codes are drawn one LED per dot, lit on black, so phone cameras can read them. Phones often couldn't read the old ones.
- Ticker speed is slower and even across its range, so every setting is readable: 1 moves about one and a half letters a second, 5 (where a new panel starts) about three, and 10 about six, close to what 5 was before. Every line, short or long, moves at the same pace. Your panel keeps its setting through the update, so the ticker looks slower afterward: raise it if you'd like it quicker.
- The panel, its ticker and the device page no longer send you to a phone app. Until you pick a team, the ticker says "Pick a team at" and the panel's IP address, and the QR code that comes back over the board every 3 minutes opens the device page. In Favorite teams with no favorites, it says "Favorites: add teams at" and the address. Setting the panel up over Bluetooth still works.
- When the panel loses Wi-Fi it says "Wi-Fi lost, reconnecting" while it tries to get back on, instead of telling you to open an app. If it's still off a few minutes later, its hotspot comes up and it says "Wi-Fi lost, scan to fix" with the hotspot's QR code: after a new router or Wi-Fi password, scan it and give the panel the new one. A router that was only down needs nothing, since the panel rejoins by itself.
- On a Wi-Fi that wants a sign-in, the QR code that comes with "Wi-Fi needs sign-in" opens the panel's device page instead of an app, and Reset Wi-Fi there puts the panel back into setup.
- Golf and racing don't do everything yet: a tour or a series can't be a favorite, in Live games or in the device page's On now list, and the panel follows a whole tour or series, not one golfer or driver.

## v2026.10.1

The first release from Apollo Automation, which now maintains Game Day Scoreboard.

- Apollo Automation now maintains Game Day Scoreboard. Updates, the installers and the release notes come from its site, and the device page's links point there.
- The button on the controller resets Wi-Fi or the whole panel without the device page, and nothing happens until you let go. Hold it: at 5 seconds the screen starts counting down, at 10 it says "Release to reset Wi-Fi", at 20 "Release to erase all" for a factory reset, and at 30 "Release to cancel". Before, a 10 second hold reset Wi-Fi while you were still holding it, and there was no factory reset on the button. Holding the button on a panel that's switched off turns it on, so you can see the countdown.
- Reset Wi-Fi keeps your saved networks. The panel restarts into setup for 15 minutes so you can give it a new network, and says "Unplug it to rejoin saved Wi-Fi": unplug it, or let the 15 minutes run out, and it goes back to the networks it knows. Factory reset still erases everything.
- A panel that runs hot, in a sunny window or a closed cabinet, dims itself a step at a time instead of cooking. A small thermometer pulses slowly in its top right corner, and every two minutes the bottom line says "Too warm, dimming". It goes back to your brightness as it cools. The device page says so too, and shows the chip temperature under Diagnostics.
- A panel that restarts twice in a row because its power dipped, as on a phone charger or a power supply too weak for it, keeps its brightness low so it stays on. A small plug pulses slowly in its top right corner, and every two minutes the bottom line says "Check power supply", until you press Clear on the device page.
- On a bar, hotel or dorm Wi-Fi that joins and then wants you to sign in on a web page, the panel says "Wi-Fi needs sign-in, use home or a hotspot" with a QR code, instead of "Can't reach ESPN" forever. The panel can't sign in to those pages, so use Reset Wi-Fi and set it up on a home network or a phone hotspot. The device page says the same, and the message goes away by itself once scores come through.
- On a network that blocks time servers (some guest, office and school Wi-Fi), the panel now sets its clock from ESPN a few seconds after joining and shows today's games, instead of saying "Getting ready" all day. It switches to a time server's clock as soon as one answers.
- Between seasons the board shows a clock in your team's colors instead of "No upcoming game" or "No live games" for months. Under the time is the next game once it's on the schedule, like "Next: at PHI Mar 26 7:05 PM" (in the ticker on a single 64x64 panel), or else the date. Outside football, the clock comes up once the next game is more than 10 days away, so a football bye week never shows it. A panel with no team picked shows the clock in gray.
- When nothing is live on a panel with no team picked, the board shows the games still to come today under "Later today", each with both logos, the start time and the TV channel, and then the latest final scores for every league it follows, not only football ("Yesterday's NHL scores"). A game drops off the list once it starts.
- When no game is left today, the "Next" card names the matchup as well as the time, like "Next: BOS at NYR Thu 6:00 PM".
- In Live games and between favorites, a new game's board comes up with both logos at once instead of one and then the other.
- The ticker's "Game situation" switch is now one switch per sport: "Down and distance" for football, "Count and at-bat" for baseball and "Match stats" for soccer. The device page shows only the ones for sports your panel follows, so turning off football's line no longer turns off the baseball count. After the update all three start where your old switch was.
- In Live games, a change to the leagues, or to the favorites they follow, takes effect right away instead of leaving the old leagues' final scores up until the next check.
- A football game you follow stays on the board until it ends. ESPN lists a college team's next game as soon as the current one kicks off, so a restart, an update, a team pick or a Favorites turn during the game could jump to next week's game.
- When the board is empty, the device page shows the panel's own reason, like "Can't reach ESPN" or "Getting ready". Its Up next list says "Not checked yet" for a favorite the panel hasn't read yet, keeping "No game scheduled" for when ESPN says there is none.
- If an update crashes as it starts and the panel goes back to the firmware it had, the panel remembers that version and doesn't install it on its own again, so it no longer restarts into the same bad update every night. The device page says the update didn't take and which version the panel went back to, and Install there still tries it by hand. A later release still installs.
- The Device card on the device page has a Diagnostics section: why the panel last restarted and when (power on, restart, update, crash, froze or a power dip), any crash, freeze or power dip since it was plugged in, free memory, the chip temperature, the last read from ESPN and the firmware version and build. It graphs the last day of Wi-Fi signal, says "Weak signal" when the signal has been below -75 dBm for most of the last half hour, and counts Wi-Fi drops with the cause of the last one.
- If the panel restarts by itself, it keeps a crash report until it's cleared, even across an unplug. Open http://<your panel's address>/gameday/crash and paste what it shows into an issue.
- A Follow beta switch on the device page offers test versions of the next release, to install from the Firmware box, or overnight with Install updates automatically on. They can have bugs, so leave it off on a panel you rely on. Turn it off and the panel offers the release once it ships.
- Home Assistant gets a Chip Temperature sensor, the reading the panel uses to dim itself when it runs hot.
- ESPHome Device Builder can adopt the panel, so you can build and install its firmware from Device Builder and add your own lines to it.
- The DIY installer's firmware runs on the Apollo Automation M-1 LED Matrix (Rev6), which shares the MoonHub75's pins.
- The demo build's made-up teams show each team's abbreviation on a badge in its colors where a logo would be, so the demo never fetches a logo.
- Kickoffs across New Year say "Tomorrow" and the right weekday. After December 31 of a year with 365 days they were a day off.
- Through a long ESPN outage, the "no update" warning and "Can't reach ESPN" stay up instead of dropping out for a moment every 256 failed checks.
- The ticker leaves out an over/under that is no real betting total.
- The panel never installs an update on its own when the version number is malformed.
- The team chooser's league tabs sit on their own row, so every league and Close fit on a phone screen.
- The device page works better with a keyboard and a screen reader: the team chooser is a labeled dialog, and the Time line, the league chips and the favorites list keep your place as the page updates.
- Install updates automatically flips as soon as you tap it, like the other switches. The firmware box no longer says "Installing" for good when an install never restarts the panel, and a layout change that fails leaves the picker as it was.
- After Reset Wi-Fi or Factory reset, the device page sends you to the panel's Game Day hotspot to set it up again.
- On the device page, each favorite's WizMote button number matches its slot after you empty one, and Favorite teams with no favorites shows your team's games, as the panel does.
- A device page opened in a browser in Ojinaga sets the panel to US Central, and one in Ciudad Juarez to US Mountain.
- After 49 days without a restart, the logo cache still makes room by dropping the logo used longest ago, not one it just showed.
