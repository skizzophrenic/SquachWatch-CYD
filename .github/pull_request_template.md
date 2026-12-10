<!--
Thanks for the pull request! Say what it does in a line or two above the
checklist. If it adds or changes a board, fill in the board section below;
otherwise delete it.
-->

## What it does



## Adding or changing a board

We may not have your board, so you are its tester: it goes on the flasher as a
**community board**, "tested by" you. See "Adding a board" in docs/BUILD.md.

- [ ] `[env:...]` in `platformio.ini`
- [ ] An entry in `tools/boards.json`, with `"owner": "<your GitHub name>"`
      and, for a new board, `"stage": "lab"`
- [ ] `web-flasher/manifest-<env>.json`, and its `<option ... data-owner="<you>" data-keys="...">`
      under COMMUNITY BOARDS in `web-flasher/index.html` (data-keys: the maker,
      nicknames and features people would search for)
- [ ] Its name in `BOARDS` in `tools/install-counter/worker.js`
- [ ] `python tools/boards.py check` passes (CI runs it too)
- [ ] Code for your board is behind its own `#if`, or in files of its own;
      changes to shared code are listed below

**Tested on the board** — CI builds a test image of your board: open this pull
request's Build run, Summary page, artifact `firmware-<env>`, and write it at
0x0. Then:

- [ ] A photo or short clip of it running
- [ ] The first lines of its serial log after a restart
- [ ] What works: screen / touch or buttons / WiFi / Bluetooth / battery / SD / anything else it has

**Shared code this changes** (files other boards build too, and why):



## After it is merged

A new board's first release offers it only under the flasher's `?lab=1` list.
Flash it from there, say it works, and it moves to the public list. If it
breaks later, issues about it are sent to you first; a community board whose
owner has not answered for a release or two stays in the build but comes off
the flasher, and goes back on when someone tests it again.
