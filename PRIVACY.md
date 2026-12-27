# Privacy

ReSettlered II collects no data about you or your games. It goes online
only in the cases below, and only to GitHub.

| When | To | What happens |
|---|---|---|
| Every start of the launcher, unless **Settings**, **Updates** is off | `api.github.com` | asks for the newest release of the chosen channel (stable or nightly); only the Windows installer's program, the AppImage, the macOS app and the Android app do this, and none of them when RecompLauncher started it |
| You press **Update** | `github.com` (release downloads) | downloads the new package and checks its sha256 against the one GitHub lists |
| You press **Download** under **Settings**, **SoundFont**, or tick GeneralUser GS in RecompLauncher's setup | `github.com` (release downloads) | downloads GeneralUser GS and its license |
| You press a button that opens a web page (GitHub, Join Discord, another ReSettlered project, the SoundFont's license, the new APK on Android) | your browser | opens the page |

Each request carries the program's name, `ReSettlered2`, as its user
agent. GitHub sees your IP address, as with any website; its own privacy
statement applies there. The Windows zip, the Linux tar.gz and a program
built from the source never look for updates.

## Discord

While the Discord app runs on the same computer, ReSettlered II tells it
what you play: the main menu, or the kind of game with the map's title and
the time since it started. This goes over a local connection to the
Discord app, which shows it to others under your name. Turn it off on the game's
ReSettlered II page, **Settings**, **Discord status**. Android has no
Discord status.

## Your files

Saved games, settings and logs stay in the data folder on your computer
([where](README.md#where-your-saves-logs-and-settings-are)). Nothing
uploads them. A bug report carries only what you attach to it yourself.
If you play through RecompLauncher, its cloud saves and crash reports can
use the saved games and the log; RecompLauncher's own privacy terms apply to
those.

On Android the app asks for access to all files so it can write them into
the [data folder](docs/android.md#data-folder) you choose; it reads and
writes nowhere else in shared storage. Kept in the app, the data needs no
such access. The system picker grants access only to the game folder or
file you select, and Android's cloud backup is off.
