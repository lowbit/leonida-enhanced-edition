# Contributing

Pull requests are welcome.

**Every single patch must be thoroughly tested on every supported version before it is accepted.** The README lists the
supported game versions.

In the pull request, say:

- what the patch changes for the player
- the game version, title ID, console model and firmware it was tested on
- what was tested in the game, with the option on and off, and what was not tested

Before you open it:

- Build it with `build/build.sh` (Docker).
- Run the checks in [src/port/README.md](src/port/README.md#offline-checks). GitHub runs the cave map check and the host
  tests on every pull request.
- New options are off by default, have a row in the LEONIDA tab, and change nothing in the game while they are off.
- Name the source of any code that is not yours in [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md).

GTA VI 01.002.001 is a test version. Do you still play it? Open an issue and say what works and what does not, with the log.
