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
needs a better one. Panels link to their release's section there.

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
- With three or four panels, Bluetooth setup, which the Game Day app uses, is off to leave the panels the memory they need. Set those panels up through the hotspot's QR code. One or two panels work as before.
- The firmware is about 160 KB bigger, to hold all of this: about 2.5 MB, in the 7.75 MB the panel keeps for it. It still installs over Wi-Fi like any update, and an update that doesn't take leaves the panel on the version it had.

## v2026.10.2

Golf and racing join the sports the panel follows, and setting up a panel takes only a phone's camera and a browser.

- Follow golf's PGA Tour or LPGA Tour like a team, from the new Golf tab on the device page or Home Assistant's Team list. During a tournament the board shows the round and the top six with their place, name and score to par, and the holes played on a 128x64 display. At the final the winner's name turns gold and fills the screen with fireworks. Between tournaments the board shows the next event and its days, and between seasons the clock.
- Follow Formula 1 or the NASCAR Cup Series the same way, from the new Racing tab. The board shows the race weekend's next session and when it starts, then the order of the session on track or the latest one, with car numbers and gaps on a 128x64 display. The race's winner gets the gold name and the fireworks, between race weekends the board shows the next race, and between seasons the clock. ESPN has no 2027 schedule for either series yet, so until it does, the clock's ticker says there's no upcoming race.
- Setting up a panel needs only your phone's camera and a browser, no app. While the panel is off Wi-Fi and its hotspot is up, its QR code joins that hotspot: the panel says SETUP and "Scan to join Wi-Fi", any iPhone or Android camera offers to join, and a setup page opens to pick your network. Once the panel is on your Wi-Fi, the QR code opens its device page, so you can pick your team from a phone on the same Wi-Fi.
- The QR codes are drawn one LED per dot, lit on black, so phone cameras can read them. Phones often couldn't read the old ones.
- Ticker speed is slower and even across its range, so every setting is readable: 1 moves about one and a half letters a second, 5 (where a new panel starts) about three, and 10 about six, close to what 5 was before. Every line, short or long, moves at the same pace. Your panel keeps its setting through the update, so the ticker looks slower afterward: raise it if you'd like it quicker.
- The panel, its ticker and the device page no longer send you to the Game Day app. Until you pick a team, the ticker says "Pick a team at" and the panel's IP address, and the QR code that comes back over the board every 3 minutes opens the device page. In Favorite teams with no favorites, it says "Favorites: add teams at" and the address. Setting the panel up over Bluetooth still works, where the app finds it.
- When the panel loses Wi-Fi it says "Wi-Fi lost, reconnecting" while it tries to get back on, instead of "open app". If it's still off a few minutes later, its hotspot comes up and it says "Wi-Fi lost, scan to fix" with the hotspot's QR code: after a new router or Wi-Fi password, scan it and give the panel the new one. A router that was only down needs nothing, since the panel rejoins by itself.
- On a Wi-Fi that wants a sign-in, the QR code that comes with "Wi-Fi needs sign-in" opens the panel's device page instead of the app, and Reset Wi-Fi there puts the panel back into setup.
- Golf and racing don't do everything yet: a tour or a series can't be a favorite, in Live games or in the device page's On now list, and the panel follows a whole tour or series, not one golfer or driver.

## v2026.10.1

The first release from Apollo Automation, which now maintains Game Day Scoreboard.

- Apollo Automation now maintains Game Day Scoreboard. Updates, the installers and the release notes come from its site, and the device page's links point there.
- The button on the controller resets Wi-Fi or the whole panel without the app or the device page, and nothing happens until you let go. Hold it: at 5 seconds the screen starts counting down, at 10 it says "Release to reset Wi-Fi", at 20 "Release to erase all" for a factory reset, and at 30 "Release to cancel". Before, a 10 second hold reset Wi-Fi while you were still holding it, and there was no factory reset on the button. Holding the button on a panel that's switched off turns it on, so you can see the countdown.
- Reset Wi-Fi keeps your saved networks. The panel restarts into setup for 15 minutes so you can give it a new network, and says "Unplug it to rejoin saved Wi-Fi": unplug it, or let the 15 minutes run out, and it goes back to the networks it knows. Factory reset still erases everything.
- A panel that runs hot, in a sunny window or a closed cabinet, dims itself a step at a time instead of cooking. A small thermometer pulses slowly in its top right corner, and every two minutes the bottom line says "Too warm, dimming". It goes back to your brightness as it cools. The device page says so too, and shows the chip temperature under Diagnostics.
- A panel that restarts twice in a row because its power dipped, as on a phone charger or a power supply too weak for it, keeps its brightness low so it stays on. A small plug pulses slowly in its top right corner, and every two minutes the bottom line says "Check power supply", until you press Clear on the device page.
- On a bar, hotel or dorm Wi-Fi that joins and then wants you to sign in on a web page, the panel says "Wi-Fi needs sign-in, use home or a hotspot" with the QR code for the app, instead of "Can't reach ESPN" forever. The panel can't sign in to those pages, so use Reset Wi-Fi and set it up on a home network or a phone hotspot. The device page says the same, and the message goes away by itself once scores come through.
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
- The Game Day app is a separate project that Apollo Automation doesn't maintain, and it may not find the panel after this update. The panel's Game Day hotspot, its device page and Home Assistant do everything the app does.
- The demo build's made-up teams show each team's abbreviation on a badge in its colors where a logo would be, the same badge the app shows, so the demo never fetches a logo.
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

## v2026.10.0

- Pick a team from MLB, the NBA, the WNBA, men's college basketball, the NHL, MLS or the Premier League on the device page, and the panel follows it the way it follows football.
- Baseball shows the inning, the count, outs and the runners on a small diamond. Hockey and basketball show the period and clock, and the playoff series when there is one. Soccer shows the minute, stoppage time, the latest goal and red cards, and follows Premier League clubs into the Champions League, Europa League and Conference League and MLS clubs into the CONCACAF Champions Cup.
- Baseball celebrates runs and home runs, and hockey and soccer celebrate goals. Basketball only celebrates the win, since a basket every few seconds would keep the screen covered.
- Favorites hold up to 16 teams from any league, in priority order. Turn on "Only today's games" to cycle through just the favorites playing today; a new panel starts with it on. Buttons 1 to 4 on a WizMote still jump to the first four.
- Live games replaces Live NFL, Live college and Live anything. Pick the leagues on the device page. A panel set to one of the old live modes keeps working.
- Live games and the On now list on the device page include every Division I men's basketball game, not only the Top 25.
- Until you pick leagues, Live games follows the leagues of your team and favorites, and the device page now says so. After you pick by hand, "Back to automatic" returns to that. When nothing is live, the page says whether the panel is showing your team or recent final scores until a game starts.
- When two favorites play at once, a new panel alternates between them. A panel that was already set up keeps showing the higher one.
- The ticker switches on the device page have names that fit every sport, with a line under each saying what it shows. "Down and distance" is now "Game situation".
- Jacksonville State is JXST, ESPN's current abbreviation, in the device page's team picker and on the panel while it loads a newly picked team. It was JVST. A panel already following them keeps its team.
- Football works the same as before.
- New "Install updates automatically" switch on the device page and in Home Assistant, off unless you turn it on. With it on, the panel installs a new release between 3 and 5 AM, never during a live game it is showing.
- A panel nobody has picked a team for no longer quietly follows Dallas. It shows live games, and when nothing is on, the latest final scores and when the next game starts. A panel in My team or Favorites with Dallas picked keeps it. Until you pick a team, the app QR code comes back for 13 seconds every 3 minutes.
- When it starts up and joins Wi-Fi, every panel shows the QR code for the Game Day app, then its address, then your game. Turn off "Show how to connect when the panel starts" to go straight to the game.
- After you set up Wi-Fi, the panel sets its clock within a second or two instead of up to a few minutes, and says "Getting ready" until then instead of "No upcoming game".
- A panel that cannot reach ESPN says "Can't reach ESPN" instead of "No upcoming game", after a restart and after a team change. Favorites no longer sits on a blank board while reads fail.
- A panel that can't get back on Wi-Fi restarts itself after a minute instead of ten, and never while you are setting it up from the app. If the app hands it a wrong password during an outage, it goes back to the network it had.
- The panel remembers up to five Wi-Fi networks. Set it up on a phone hotspot for a tailgate or a bar and it still knows your home network when it gets back; it joins whichever saved network it can see, trying the last one that worked first. The device page lists them and can forget one. Reset Wi-Fi and Factory Reset still clear them all.
- Each panel's setup hotspot has its own name, like "Game Day 2f6a70", shown on the panel's setup screen, so two panels in one house are easy to tell apart.
- Long Wi-Fi names, and names with a curly apostrophe like an iPhone hotspot's, show correctly while the panel joins. Accented letters in names show too, instead of a box.
- A postponed, canceled or suspended game no longer shows as Final, and a suspended game no longer gets a WINS splash.
- A game whose kickoff time isn't set yet, like a college game two weeks out, shows "Sat TBD" instead of a made-up time like "Fri 11:00 PM", and the panel finds that game's scoreboard on the right day.
- Bowl and playoff games show their name, like "Rose Bowl" or "NFC Wild Card", at the start of the pre-game ticker and under the score on the device page.
- After you change teams, both logos are there when the scoreboard shows up, instead of popping in one at a time.
- The device page works better with a screen reader. Switches say whether they are on or off, the brightness and speed sliders, menus and team search have names, and the mode, league and picker tab buttons say which one is chosen.
- Live modes use much less data when nothing is on: the panel waits for the next kickoff instead of checking every 2 minutes. During a game it checks every 10 seconds, as often as ESPN updates, and when ESPN has trouble it waits longer between tries.
- Home Assistant: Game Status changes when a game starts, scores or ends instead of every few seconds, and the free memory sensors read every 5 minutes instead of every 30 seconds and are off on a newly added panel, so your history grows much more slowly.
- On the device page, quick taps on modes, leagues, favorites and switches no longer leave the page showing something the panel didn't save. In Favorite teams with no game ahead, the page says "None of your favorites has a game coming up".
- When the panel stops answering, the device page dims the board and says "Panel not answering since 9:41 PM" instead of only turning the dot grey. Reboot says the panel is restarting and the page reconnects on its own when it's back. Reset Wi-Fi and Factory reset say the panel is restarting into setup, where this page can't follow it.
- The device page's panel picker names the panel we ship: "One 128x64 panel", or two 64x64 side by side. Before, you had to pick "Two panels wide" for one panel.
- Built your own? The DIY installer at gamedayscoreboard.app asks whether you have one 64x64 panel or a 128x64 (or two 64x64 side by side) and installs the matching firmware, so a two-panel build starts on the whole board.
- The hidden demo (do=demo) is gone from the regular firmware.
- During a game the panel asks ESPN for just that game instead of the whole day's scoreboard, about a tenth of the data it downloaded before. The device page shows how much the panel has pulled from ESPN since it started, for anyone on a capped plan.
- The device page's header shows a GD mark instead of a football. The lines under the Live games and Favorite teams bars now name the settings that decide the behavior: Switch every, the favorites' slot order, and Alternate.
- A team logo that will not download is asked for less and less often, instead of every 15 seconds, and a logo that ESPN refuses waits much longer. The score keeps updating as before, and the logo shows up once a request goes through.

## v1.5.5

- Switching games no longer freezes the panel.
- A wrong Wi-Fi password in the app no longer leaves the panel offline.
- A Wi-Fi drop under 10 seconds no longer shows "Wi-Fi lost".
- The device page shows "data stale" when updates stop.

## v1.5.4

- A Game Day Scoreboard controller with a 128x64 panel now starts up using the whole panel. Before, a freshly installed or factory-reset panel drew the picture twice side by side (two setup QR codes) until you picked the panel size. DIY builds on a 64x64 panel are unchanged.

## v1.5.3

- The panel has your scoreboard up sooner after a restart or an update. It no longer starts Bluetooth on every boot, which slowed down joining your Wi-Fi. Bluetooth only comes on when the panel needs setting up. This replaces the v1.5.2 change, so the panel picks your strongest Wi-Fi access point again.
- Setting up a panel in the Game Day app, the list of Wi-Fi networks shows up right away instead of after about 10 seconds, and the panel shows the name of the network it is joining.
- "Switch every" goes down to 1 minute, and a new panel starts at 1 minute. Choosing 1 minute no longer puts the panel back in My team the next time it restarts.
- The panel's log no longer shows your Wi-Fi password after you set it up from the app.
- No more gray or white bar down the right edge of the panel. It was a scrollbar that should have been turned off in v1.4.1.
- Refresh Now works in Favorites mode. It re-reads the team on the board.

## v1.5.2

- The panel has your scoreboard up sooner after a restart or an update. It now rejoins the Wi-Fi access point it used last time, instead of spending about 8 seconds searching for networks first. A restart goes from about 17 seconds to about 8 before scores show.

## v1.5.1

- Adds firmware for the Game Day Scoreboard controller, and the installer at gamedayscoreboard.app now installs that version by default.
- Built your own panel on a MoonHub75 board? Install from the DIY installer at gamedayscoreboard.app/install/diy/ instead. Panels that are already set up keep updating over WiFi as before, each with the firmware for its own board.

## v1.5.0

- The panel gets to your scoreboard sooner after it starts. It checks for Wi-Fi and the time every half second instead of every five, and in My team it remembers your team's next game for a day, so it can skip a download on the way.
- The start-up screen now stays up, saying "Looking up scores", until your scoreboard is ready, for up to 10 seconds. You no longer see a board of dashes with "Loading" underneath first.
- Changing your team or the mode shows "Looking up scores" while the new game loads, instead of a half-empty board that says "Loading" or "No upcoming game".

## v1.4.5

- During Bluetooth setup the panel can now tell the Game Day app which Wi-Fi networks it can see, strongest first, so you can pick yours from a list instead of typing its name. The list needs an app version that asks for it; setup works the same as before either way.
- A panel that is not set up yet now says "Pick a team in the Game Day app or at" its address, instead of telling you to open its web page on your phone. Picking a mode or a favorite now counts as setting it up too, as does picking the team it already shows (Dallas out of the box), so the prompt goes away from the app, the page or Home Assistant.

## v1.4.4

- While the panel is waiting to be set up, or has lost its Wi-Fi, it now takes turns showing its message and a QR code. Point your iPhone camera at the code: it opens the Game Day app if you have it, or the setup page at gamedayscoreboard.app if you do not.
- A panel waiting to be set up says SETUP and points you at the Game Day app again, instead of switching to the hotspot instructions half a second later. The hotspot instructions still come round in turn, for setting it up without an iPhone.
- On two chained panels the QR code sits on the left with the words beside it, so nothing has to take turns.
- Once a new panel joins your Wi-Fi it shows the QR code for the app instead of a fast-scrolling address. The address still takes a turn when "Show address at boot" is on, split over two lines so it stays still, and holding the boot button shows the full address for 20 seconds. A panel that already has a team shows just its address at start-up, as before, with no QR code.
- Text on the setup screens no longer scrolls fast. The few lines that are too long to fit, like a long Wi-Fi name, now scroll slowly enough to read.
- Holding the boot button on a panel that is not set up yet no longer blanks the screen until a restart. Off Wi-Fi, the setup and Wi-Fi lost screens now always stay up.
- If handing the panel a new Wi-Fi password from the app fails, a panel that lost its Wi-Fi keeps saying so, instead of switching to the hotspot instructions.

## v1.4.3

- The firmware no longer names a specific controller board. It runs on any ESP32-S3 HUB75 controller wired to the MoonHub75 pinout, and the update manifest moved to firmware/moonhub75/. Panels on v1.4.2 or older will not see this update by themselves: install once over USB from gamedayscoreboard.app and updates resume from there.

## v1.4.2

- The panel now checks gamedayscoreboard.app for firmware updates instead of the old GitHub Pages address.
- New setup, privacy and support pages at gamedayscoreboard.app.

## v1.4.1

- The panel lights up whenever it has power. It no longer comes back dark because it happened to be off when the power went out.
- Turning the panel back on redraws the whole board. It used to return with only the ticker moving and the score, logos and clock still black.
- Changing the team or the mode turns the panel on, from the page, the app or Home Assistant. So do the four favorite buttons, and brightness up and night, on the remote.
- One consequence of always lighting up: a panel you switched off comes back on after a firmware update, and after the restart it does when it cannot find its Wi-Fi.
- A team logo that fails to download is asked for again a few seconds later, instead of leaving an empty square until you change teams.

## v1.4.0

- The panel now says "Wi-Fi lost, open the Game Day app" instead of leaving an old score on the screen, and Bluetooth switches back on so the app can hand it a new password. A panel that cannot get back on Wi-Fi restarts itself after ten minutes.
- When scores stop updating the ticker says how long it has been since the last one, instead of a bare asterisk that meant nothing.
- A college team in a favorite slot now finds its games. It was asking the NFL scoreboard.
- The boot screen shows an address you can actually type, and holding the boot button warns you before it erases your Wi-Fi, with five seconds to let go.
- "Switch every" can be set as low as 1 minute.
- After a game ends the panel moves on to the next one instead of sitting on a final, even when ESPN keeps reporting the finished game.
- The live modes show your team instead of an empty board when no game is on, and go back to live games the moment one starts.
- Refresh Now re-reads the schedule instead of only re-polling the game already on the board, so a game that moved, was postponed or has finished shows up as soon as you press it. For the first six hours after a restart the button did nothing at all.

## v1.3.8

- After connecting, the panel points at the Game Day app first and shows its address as the fallback. Holding the boot button still shows the address.

## v1.3.7

- Fixes the restart loop from v1.3.0 onwards. Bluetooth now runs only while the panel has no Wi-Fi (first setup, or after Reset Wi-Fi) and switches off once it is connected, so scores and updates have their memory back.

## v1.3.5

- The panel shows "Setup, open the Game Day app" while it waits to be set up over Bluetooth, and "Joining Wi-Fi" while it connects, instead of sitting on the boot screen.

## v1.3.4

- Fixes panels restarting every minute after the Bluetooth update. Bluetooth and secure-connection buffers now live in the larger PSRAM, so score fetches and update checks have room again.

## v1.3.3

- After Reset Wi-Fi (button or the 10 second boot hold), the panel now offers its hotspot and Bluetooth setup within a second of restarting instead of a minute later.

## v1.3.2

- Hold the boot button for 10 seconds to reset Wi-Fi. The panel forgets its network and restarts into setup mode; team, favorites and the rest of your settings stay. Shorter holds still show the page address.

## v1.3.1

- Reset Wi-Fi button on the page and in Home Assistant. The panel forgets its network, restarts, and waits for setup from the app over Bluetooth or through its hotspot.
- Factory reset button. Erases everything the panel remembers, including the team and favorites, then restarts.

## v1.3.0

- Set up Wi-Fi from your phone over Bluetooth. The panel advertises while it has no network; the Game Day iPhone app finds it and sends your Wi-Fi details. The hotspot and captive portal still work as before.

## v1.2.0

- New "Favorite teams" mode. Set up to four favorites on the page (the same slots the remote buttons use), and the panel cycles through their next games. When one of them is about to kick off, the panel locks onto that game and follows it like My team does, then goes back to cycling after the final.
- Lock-on time (default 15 minutes before kickoff) and how long the final stays up (default 30 seconds) are adjustable from the page.
- Two favorites playing at once: the panel sticks with the one higher in your list, or alternates between them if you prefer.
- The Favorites card has arrows to reorder the slots. In Favorite teams mode the order is the priority.
- Up next lists every favorite's next game while this mode is on.
- A WizMote button press in this mode jumps to that favorite and stays in the mode.

## v1.1.6

- Installer page and README no longer name browsers. No change to the firmware.

## v1.1.5

- Installer page wording under the demo video. No change to the firmware.

## v1.1.4

- The installer page plays the demo, and the README shows a touchdown, so you can see what you're getting before you flash. No change to the firmware itself.

## v1.1.3

- The device page no longer offers to install a version older than the one running (the panel treats any different version as an update; the page now checks which way).
- The Discovery toggle in the Remote card no longer picks up a phone browser's default button styling.

## v1.1.2

- The device page's cards flow in two columns with no gaps: a short card no longer leaves a hole beside a tall one.

## v1.1.1

- The possession marker is a gold underline under the team with the ball (under the score on a single panel), so it visibly jumps from one side to the other. The first cut of it was two dots in the middle that barely moved.

## v1.1.0

- Fireworks. Touchdowns and the win now set off fireworks on the panel behind the splash text, in the team's color. Field goals and extra points keep the quick color flash.
- Possession is a gold underline under the team with the ball. Team names stay in their own colors instead of turning gold, which read like the teams had swapped.

## v1.0.1

- The firmware box shows the version that's actually running after an update, without a manual refresh.
- Cards on the device page no longer stretch to match their neighbour, so Remote is as tall as its contents.

## v1.0.0

- First full release. One firmware for one or two panels, installed from the browser, with the team, layout and every other setting on the panel's own page. No Home Assistant needed.
- Next-game card with the line, TV and kickoff; live scoreboard with clock, down and distance, possession and timeouts; full-screen celebrations; a final that lingers, then the next game.
- Device page: mirrors the panel and its celebrations, lists the next three games, holds favorites for a WizMote remote, live modes that follow any game in progress, and updates the firmware over WiFi.
- Since v0.8.4: the installer pins its loader with an integrity hash and describes the current setup flow; the firmware box no longer reads "unknown" after a reboot (the first update check ran before the clock was set); Check for updates stays quiet during an install.

## v0.8.4

- A Setup card gathers the things you set once: the matrix pictures, the timezone, and the startup line, now labelled "Show the page address when the panel starts" with a note on what it does. Device is back to firmware, refresh, reboot and diagnostics.

## v0.8.3

- The mode picker is a row of buttons above the team bar: My team, Live NFL, Live college, Any live game. In a live mode the team bar becomes a one-line explanation with a small "switch every N min" field instead of the big slider.
- Hidden things on the page now stay hidden. A styling slip let some hidden rows show anyway, which is why the rotation slider was always there.
- Release notes on the device page are a bullet list again instead of one run-on paragraph. The page fetches the full notes from GitHub when it can and falls back to the short summary in the manifest.

## v0.8.2

- The board fills in right after boot again. Since v0.8.0 the season schedule for "Up next" was downloaded before the game, which held the board on "Loading" for up to half a minute. The game comes first now and the list follows a moment later.
- The page reloads itself after an install again. It was waiting for a version field the device no longer sends in the plain state, so it sat on "Installing" after the panel had already rebooted.
- A hidden demo for showing the panel off without a live game: POST /gameday/action?do=demo plays a scripted game with real splashes for about 50 seconds, then live data resumes.
- The "Preview setup screen" button is gone from the device page. The boot button still shows the address on a long press.

## v0.8.1

- Ready for ESPHome 2026.9: the timezone picker and the "Connecting to" screen use the new APIs, and the firmware still builds on 2026.8. No visible change.

## v0.8.0

- "Up next" on the device page: the three games after the one on the board, with the opponent's logo, home or away, kickoff in your timezone and the TV network when ESPN lists one. Refreshes with the schedule every 6 hours.
- The page now celebrates too. When the panel splashes a score, the same text flashes over the board on the page in the team's color.

## v0.7.2

- The Power switch and Brightness now take effect at boot. A panel that was switched off before a power cycle came back lit at a default brightness with the page showing it off, and turning it on jumped to your brightness setting. Both are applied as soon as the display starts.

## v0.7.1

- A panel that already has a team no longer sits on the setup screen for 45 seconds after every boot. It shows its address for 3 seconds and goes straight to the scoreboard. A new panel keeps the long setup screen, and it disappears the moment a team is picked.
- New "Show address at boot" toggle on the Device card, for skipping even the 3 seconds.

## v0.7.0

- The device page talks to the scoreboard directly instead of going through Home Assistant style entities, so it is faster to react and no longer limited by the 255-character cap those entities had. Nothing looks different; team changes, favorites, timezone and toggles all land the same way.
- Slimmer in Home Assistant: the page-only settings (favorites, timezone, ticker toggles, opponent splashes, rotation, panel count, preview button, the raw Game sensor) no longer appear as entities. Team, Mode, Power, Brightness, Scroll Speed, Select Page, Game Status, Last Play, Firmware, Refresh Now, Reboot and the WizMote switches stay.

## v0.6.0

- One firmware for both layouts. The installer has a single Install button, and a Panels card on the device page shows two pictures: click the one that matches your matrix (one 64x64 panel, or two side by side) and the panel restarts using it. A fresh install starts on one panel, so the setup screen is readable on any matrix.
- If you were on the two-panel build before this update, the panel comes up on the left panel only until you click the two-panel picture once. It remembers after that.
- Team logos use ESPHome's current image platform (no change on the panel, just quieter builds).

## v0.5.3

- The network name is gameday-xxxxxx.local again, with the panel's own six-character suffix, so two panels on one network never collide. The setup screen and the ticker hint show the exact name.
- Check for updates no longer pops a message when there's nothing new; the firmware row says so.

## v0.5.2

- The panel is now reachable at gameday.local (no more six-character suffix in the name).
- The setup screen reads like instructions: "On your phone, open gameday.local, or 10.10.10.97, then pick your team", and the hotspot screen says a setup page will open after joining. The ticker hint says the same until a team is picked.

## v0.5.1

- The setup screen shows the address itself in the larger font ("http://10.10.10.97", or just the address on a single panel) with "pick your team here" under it, so nothing important scrolls.
- A "Preview setup screen" button on the Device card plays the three setup screens on the panel (hotspot, connecting, address) without touching WiFi.

## v0.5.0

- Check for updates now answers. The button reads "Checking" for a few seconds and then the page says "You're up to date" or "Update available", instead of quietly doing nothing when there's no newer version.
- A real setup screen at boot. It says "Join WiFi: Game Day Scoreboard" while the hotspot is up, "Connecting" with the network name once credentials are saved, and "Open http://<address> to pick your team" for 30 seconds once it's on WiFi, with a progress bar while it works.
- Until a team has been picked once, the ticker starts with "Setup: http://<address>" so a new panel tells you where its page is.
- Hold the controller's boot button for 1.5 seconds and the address screen comes back for 15 seconds.

## v0.4.3

- The clock on the panel now comes from ESPN's raw clock and period instead of their pre-formatted text, which lagged a poll or two behind the down and distance. Everything on the board updates together.

## v0.4.2

- Switching teams is fast now. The panel shows the new team's name and logo immediately and fills in the game a second later, and the old opponent's logo clears instead of lingering.
- Logos come from ESPN already shrunk to 64 pixels (about 3KB instead of up to 95KB), so they load in well under a second and no longer stall the display while decoding.

## v0.4.1

- After an update from the device page, the page reloads within a few seconds of the panel coming back instead of up to 45 seconds later. It now watches the running version number rather than waiting to see the connection drop.

## v0.4.0

- WizMote remote support. Turn on discovery in the Remote card, press any button on the remote, and it's paired. ON and OFF control the panel, the brightness buttons work, NIGHT dims it.
- Four favorite teams. Set them in the Favorites card; buttons 1 to 4 on the remote switch the panel to that team (and back to My team mode if it was showing live games).

## v0.3.0

- Live game modes. A new Show dropdown on the device page: My team, Live NFL, Live college, or Live anything. In a live mode the panel picks a game in progress at random, follows it, and jumps to another when it ends or when the "switch games every" timer runs out (2 to 30 minutes, default 5).
- In live modes both teams get scoring splashes with their abbreviation, and the winner gets the final splash.
- The device page uses the width of the screen: bigger board and side-by-side settings on desktop.

## v0.2.5

- After installing an update from the device page, the page now reloads itself as soon as the panel is back, instead of waiting on the slow reconnect.
- The Time card is one line: the zone the panel is using and where it came from. The dropdown only appears if you ask to choose manually.

## v0.2.4

- The timezone now sets itself from whatever browser opens the device page. Picking a zone by hand turns that off so your choice sticks; the "Set from this browser" toggle in the Time card turns it back on.
- Shorter timezone list (US, Canada, Mexico, UK, Central Europe, Australia, UTC) and the stray "Display name" entry is gone.
- Removed the "Game clock in the ticker" toggle. The clock has its own row on the panel.

## v0.2.3

- A proper timezone list: all of North America plus the common zones worldwide.
- The device page notices the timezone your browser is in and offers it with one tap when the panel is set to something else.
- The Team and Timezone dropdowns show their real values after a reboot. A code-generation slip had wired the stored team into the Timezone dropdown and left Team blank, so the page said "No team chosen" even though the panel was following the right team.

## v0.2.2

- Fixed every control on the device page. ESPHome 2026.8 changed how its web server names entities, so team changes and toggles were silently failing with a 404. They work now.
- Over-the-air updates. The panel checks this project's releases every six hours. When a newer version exists, the Device card shows an Install button and the update runs over WiFi.
- Added a Check for Updates button.
- Every HTTPS request, including firmware downloads, is now certificate-verified.

## v0.2.1

- The team chooser has an "On now" tab: today's NFL and FBS games straight from ESPN, live games first. Tap the side you want to follow.
- Control requests from the page retry once and report the HTTP status if they fail.

## v0.2.0

- New device web page: a live board that mirrors the panel, a team chooser with logos and search, and settings grouped in plain language. Replaces the stock ESPHome entity list.
- The stored team and timezone are published again after the network comes up so the page shows the right values after a reboot.

## v0.1.3

- Kept the game clock on one line. "12:34 - 2nd" was wrapping onto the down and distance row.

## v0.1.2

- ESPN is polled every 5 seconds during a game.
- Two-panel layout: down and distance under the clock (red in the red zone), records under the logos, abbreviations in team colors with the team holding the ball in gold.
- The ticker sits on the very bottom row with a clear gap above it.

## v0.1.1

- Game clock and quarter shown in large type under the scores during the game.
- Fetching moved to its own task so the ticker keeps scrolling during downloads.
- Polling every 10 seconds during a game.
- No more reboot after 15 minutes without a Home Assistant connection.
- College teams labelled NCAAF in the team list.

## v0.1.0

- First release. Standalone football scoreboard for HUB75 LED matrix panels: flash from the browser, join WiFi, pick a team on the device page, and the panel follows the game from ESPN with no Home Assistant needed.
