---
title: "Get support"
description: "How to get help with Apollo Automation Pulse: Apollo Automation's support for the M-1, GitHub issues for firmware bugs, what to include, and where to find the crash report."
sidebar:
  order: 5
---

Try [Troubleshooting](/help/troubleshooting/) and [What the panel is telling you](/help/panel-messages/) first. Most problems have a fix there.

## Bought an Apollo M-1?

For anything about the hardware, like lines or dead pixels that a restart and reseating don't fix, a missing or damaged part, or an order, contact Apollo Automation:

- **Email:** support@apolloautomation.com
- **Contact page:** [apolloautomation.com/pages/contact-us](https://apolloautomation.com/pages/contact-us)
- **Discord:** Apollo Automation's [Discord community](https://discord.apolloautomation.com/), for live help from the team and other owners
- **Forum:** Apollo Automation's [forum](https://forum.apolloautomation.com/), for questions and tips

General questions about using the panel are welcome there too. For a bug in the firmware, open an issue on GitHub, below.

## Open an issue on GitHub

Firmware bugs and feature requests go on GitHub. [Open an issue](https://github.com/ApolloAutomation/gameday-scoreboard-main/issues) and pick the bug or feature form. Bug reports from any panel are welcome, whether it's an Apollo M-1, a scoreboard75 controller board or a board you built. Issues are public, so leave out Wi-Fi passwords.

Include what you can of this:

- **What happened.** What the panel was doing, and what it said on the screen.
- **The firmware version.** It's in the Device card on the device page, next to **Firmware**.
- **The controller.** An Apollo M-1, the scoreboard75 controller board, or the board you built it on.
- **The panel layout.** Which picture is picked under **Matrix** in the Setup card: **One 64x64 panel**, **One 128x64 panel**, **Three wide**, **Four wide** or **Two rows of two**, and for two rows of two, **How the rows are mounted**.

<figure class="page-shot">

![The Matrix pictures in the Setup card](../../../assets/page/page-setup-matrix.png)

<figcaption>The Matrix pictures in the Setup card, with One 128x64 panel picked</figcaption>
</figure>

A photo of the panel showing the problem helps too.

### The crash report

If the panel restarted by itself, after a crash, a freeze or a power dip, it keeps a crash report about the last one, even across an unplug, until the report is cleared. Open `http://<your panel's address>/gameday/crash` in a browser, like `http://gameday-2f6a70.local/gameday/crash`, and paste what it shows into your issue. A `count` of 0 means no crash is saved. Otherwise `count` is how many such restarts there have been since the report was last cleared.

Built from source? In the firmware repo, `python3 scripts/crash_report.py <panel address>` prints the same report and turns its addresses into function names, files and line numbers. It decodes against the firmware of the matching release on GitHub, or against your own build with `--elf` and the path to its `firmware.elf`, using the tools that compiling the firmware installs. Add `--clear` to empty the panel's report after printing it.
