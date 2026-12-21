# GTA6 Custom Radio: Stations edition

Put **your own radio stations** on GTA VI's radio wheel, as many as 12, each with its own name and logo. A station is one small text file: say which songs it plays by **title, artist, album, genre, folder or Jellyfin playlist**, and it plays them. The songs come from your **music folder** and from your **Jellyfin** server. With game audio on, you hear the music coming from your car, muffled through closed doors and fading as you walk away.

This is a fork of [GTA6 Custom Radio](https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/tree/main) 1.9.5, on the `multi-station` branch. It plays local music and Jellyfin only: YouTube, YouTube Music, SoundCloud, Spotify, Apple Music, TIDAL, Plex, Subsonic and internet radio are taken out. It replaces the original mod: it uses the same plugin and folder, so install one or the other.

**Getting it:** this branch has no release of its own. Download the `GTA6-Custom-Radio` ZIP from the newest green [build of the `multi-station` branch](https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/actions/workflows/build.yml?query=branch%3Amulti-station), extract it and run the installer **inside** it. The download links on the original mod's page, and the installer on its own, install the original mod instead.

**DJ preview:** the `dj-preview` branch adds a DJ that talks between songs, in character, with a natural-sounding voice. See [DJ (preview)](#dj-preview). Its builds are on the [`dj-preview` build page](https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/actions/workflows/build.yml?query=branch%3Adj-preview).

[Stations](#stations) · [Station logos](#station-logos) · [DJ (preview)](#dj-preview) · [Jellyfin](#jellyfin) · [All settings](SETTINGS.md)

## Quick start

For **GTA VI 1.0.2.1 on Windows** with a VISE-compatible runner. Using Frontier? Read the [Frontier setup instructions](#frontier) first.

1. **Close the game.** Extract **the whole ZIP outside your game folder** and run `Install-GTA6-Custom-Radio.cmd` inside it.
2. **Choose [1] Install / Update** and select your runner folder. At the [VISE prompt](#which-vise-option-should-i-pick), choose **1** for a fresh install or **2** to keep a working VISE.
3. **Add music.** Put songs in the `music` folder of your [radio folder](#where-your-files-live), or set up [Jellyfin](#jellyfin).
4. **Start the game once.** It makes a `stations` folder with **Custom.ini** (every song, on the wheel) and four examples that are off. Get in a car and pick **Custom** on the radio wheel.
5. **Make your own stations.** Open **Pause → Custom Radio Settings → Sources → Stations**, choose **New Station**, pick its songs, name and logo, and restart the game. See [Stations](#stations).

![Custom Radio playing Blinding Lights by The Weeknd, with Now Playing, playback progress and keyboard and controller shortcuts](docs/screenshot.png)

[Controls](#controls) · [Settings](#in-game-settings) · [Install or update](#install-or-update) · [FAQ](#faq) · [Troubleshooting](#troubleshooting) · [Credits](#credits)

## Stations

Every `.ini` file in the `stations` folder (beside `radio.ini`) is one station, with its own place on the radio wheel. Make and change them in the game's [Stations menu](#stations-menu), or edit the files with Notepad. Then **restart the game**: stations are read when the game starts. New songs in the music folder join the stations they belong to within a few seconds, without a restart.

```ini
; stations\Rock Radio.ini
name = Rock Radio
genre = Rock; Metal; Punk
exclude_genre = Pop Rock
```

Save that as `Rock Radio.ini`, put `Rock Radio.png` next to it, restart, and **Rock Radio** is on the wheel with that logo, playing every rock, metal and punk song you have, except pop rock.

| Key | Default | What it does |
| :--- | :--- | :--- |
| `name` | the file name | The station's name on the radio wheel. |
| `icon` | a picture named like the file | Its logo on the wheel: a picture in the stations folder, the radio folder, or a full path. See [Station logos](#station-logos). |
| `enabled` | `1` | `0` keeps the file but leaves the station off the wheel. |
| `order` | `0` | Its place on the wheel among your stations: lower first. The same number: by file name. |
| `shuffle` | empty | `1` random order, `0` in order, empty: **Playback → Shuffle**. |
| `local` | `1` | Songs from the music folder. `0` for none. |
| `jellyfin` | `1` | Songs from Jellyfin, when it's set up. `0` for none. |
| `folder` | empty | Only songs in these folders of the music folder, and the folders inside them, e.g. `folder = Rock; Old\Sixties`. |
| `jellyfin_playlist` | empty | Only songs in these Jellyfin playlists, by name. Empty: the whole Jellyfin library. |
| `library_source` | empty | Only Jellyfin library songs from these Jellyfin libraries, by name. Empty: every library `jellyfin.ini` reads. Playlists are taken as they are. |
| `title`, `artist`, `album`, `genre` | empty | Only songs that match. See below. |
| `exclude_title`, `exclude_artist`, `exclude_album`, `exclude_genre` | empty | Songs that match are taken off again. |
| `match` | `contains` | `exact`: a value has to be the whole field, not just a part of it. |
| `dj` | empty | A DJ that talks between songs: a file in the `dj` folder (`dj = Bandit`). See [DJ (preview)](#dj-preview). |
| `dj_every` | `3` | The DJ talks after the first song, then after every this many songs (1 to 50). |

**How songs are chosen:**

- **Several values** in one key are separated by `;`, and **any one** of them is enough: `artist = Daft Punk; Justice` plays both. You can also write a key on several lines.
- **Several keys** must **all** match: `genre = Jazz` with `folder = Vinyl` plays only jazz from the Vinyl folder.
- **Leave a key empty** to not filter on it. A station with no filters plays every song from its sources.
- Case doesn't matter, and a value matches **anywhere** in the field: `rock` matches *Indie Rock* and *Rock and Roll*. With `match = exact` it doesn't.
- `*` and `?` are wildcards for the **whole** field: `title = The *` matches titles that start with "The ".
- `artist` matches each of a song's artists on its own, so `artist = Rihanna` also finds *Calvin Harris, Rihanna*. Jellyfin songs match their album artist too; a local file uses its album artist only when it has no artist tag.
- Local songs use their tags: title, artist, album and genre. A song without a title tag goes by its file name. ID3 genre numbers like `(17)` count as their names (*Rock*). Jellyfin songs use what Jellyfin knows about them.
- A song that's on several stations plays on each of them.

**Examples** (the game writes these into the stations folder, switched off; set `enabled = 1` to try one):

| File | What it plays |
| :--- | :--- |
| `Example - Rock Radio.ini` | `genre = Rock; Metal; Punk; Grunge` and `exclude_genre = Pop Rock` |
| `Example - Holiday Hits.ini` | `title = Christmas; Xmas; Jingle; Santa; Snow; Sleigh` |
| `Example - French Touch.ini` | `artist = Daft Punk; Justice` with `match = exact`, local songs from the `Electronic` folder plus Jellyfin |
| `Example - Road Trip.ini` | `jellyfin_playlist = Road Trip` with `local = 0` and `shuffle = 0`: one Jellyfin playlist, in its own order |

**Tuning in:** each station is its own slot on the radio wheel. Speakers and stereos you tune to one of your stations play that station. Other drivers and shops ([World radios](#in-game-settings)) only ever pick your **first** station, the one with the lowest `order`.

**Good to know:**

- At most **12** stations go on the wheel. More enabled files than that: the ones that come last in wheel order are left out, and `radio.log` names them.
- With no station enabled, the wheel gets one **Custom** station with all your music, so the radio is never empty.
- A station whose songs aren't found yet (Jellyfin still connecting) shows **Finding this station's songs...**; one with no matching songs stays silent. `radio.log` lists each station with its number of songs, and any line in its file it didn't understand.
- The station keys (**Next / Previous station**) don't switch stations while your stations are on the wheel: pick them on the wheel. With `mode=hotkey` or `mode=radio_off` in `radio.ini`, your stations aren't on the wheel and those keys switch between them.
- Reading tags is quick after the first time: the mod keeps what it read in `cache\tags.txt`.

### Stations menu

**Pause → Custom Radio Settings → Sources → Stations** lists every station file, in wheel order, the ones that are off too.

- **Open Stations Folder** opens the folder in Explorer, for logo pictures and the files themselves.
- **New Station** makes `New Station.ini` with every song, after your other stations on the wheel, and opens it.
- **Select a station** to change it. Each row is one key of its file: **On the wheel** (`enabled`), **Name**, **Logo** (`icon`), **Shuffle**, **Music folder** (`local`), **Folders**, **Jellyfin**, **Jellyfin playlists**, **Jellyfin libraries** (`library_source`), **Title**, **Artist**, **Album**, **Genre**, the four **Leave out** rows (`exclude_…`), **Matching** (`match`), **Place on the wheel** (`order`), **DJ** (`dj`) and **DJ talks every** (`dj_every`).
- **Logo** says which picture the station shows, or that it has none and shows the default logo.
- Separate several values with `;`, as in the file. An empty row doesn't filter: **Any**, **None**, **All** or **Whole library**.
- **Remove Station...** moves the station's file to `stations\removed` after you confirm. To bring it back, move the file back to the `stations` folder.

The menu changes only the line it saves and keeps your comments and other lines. If the file was changed outside the menu while it was open, nothing is saved: back out, select the station again and redo the change. Changes take effect after you **restart the game**. The file name doesn't change when you rename a station: rename the file in Explorer if you want to.

## Station logos

Every station can have its own logo on the radio wheel:

- Put a picture with the **same name as the station file** next to it: `Rock Radio.png` for `Rock Radio.ini`.
- Or name a picture with `icon = rock-logo.jpg`. It's looked for in the stations folder, then beside `radio.ini`. A subfolder (`icon = logos\rock.png`) or a full path (`icon = D:\Pictures\rock.png`) works too, and without an extension (`icon = rock`) any picture of that name does.
- PNG, JPG, BMP, GIF, TIFF and WebP all work.
- Use a **square** picture, ideally 256 × 256. A picture that isn't square is cut square from the middle.
- A station without its own picture shows the default logo: `logo.png` beside `radio.ini` if you have one (`custom_logo=` in `radio.ini`), otherwise the built-in **CUSTOM** artwork.

Logos need VISE 0.4 or later. VISE keeps 16 pictures for all the mods it runs, and each station logo takes one, so with other picture-heavy mods some logos may not show; the station then shows the default logo and `radio.log` says so. Restart after changing a picture.

If a logo doesn't show, search `radio.log` for `logo:` and for the station's name. It says which picture each station uses (or why it has none), and `station 2's logo is ready` once VISE has it. A station keeps the default logo until then.

Pictures reach the wheel through VISE's **picture override**. `radio.log` repeats what VISE says about it (`logo: VISE's pictures: ready, its picture override for the wheel: ready`). When it isn't on, every station shows the default logo and `radio.log` says so. VISE's own log, `vise.log` beside `vise_core.dll`, then says why on its `game ui: picture asset override` line; a newer VISE may fix it.

## DJ (preview)

A DJ can talk between the songs of any station: it reacts to the song that just played and introduces the next one, in character. This is a preview: it works, but it hasn't had much testing in the game yet.

**Give a station a DJ:** add `dj = Bandit` to its file, or use **Stations → (the station) → DJ**. The DJ talks after the first song, then after every 3 songs (`dj_every`). It only talks when a song ends by itself. Skipping a song skips the DJ, and pressing Next while it talks goes straight to the next song.

**Bandit** comes with the mod. He's an original character: a wisecracking raccoon who runs a pirate station out of a van full of stolen gear. His file, `dj\Bandit.ini`, holds his name, how he talks, his 20 lines and his voice. Copy it to make your own DJ: `dj\Rex.ini` is `dj = Rex`.

**What it says** (`writer` in `dj.ini`):

- `lines` (the default): one of its lines with the songs filled in. Free, and it works offline. A line can use `{title}`, `{artist}`, `{album}` and `{genre}` (the song that played), `{next_title}`, `{next_artist}`, `{next_album}` and `{next_genre}` (the next one), `{station}` and `{dj}`. A line is skipped when a song has nothing for one of them.
- `claude`: Claude writes each one fresh, from the station's name and the two songs. You need an Anthropic API key: put it in `claude_api_key`, or set the `ANTHROPIC_API_KEY` environment variable. It uses Claude Opus 5.5 (`claude_model`) and costs about half a US cent per line. Refusal fallbacks are on: when Claude's safety checks decline a line, the model Anthropic recommends for that case writes it instead. When Claude can't be reached, the DJ says one of its lines.

**Its voice** (`voice` in `dj.ini`). Windows' built-in voices aren't used.

- `kokoro` (the default): a [Kokoro](https://github.com/remsky/Kokoro-FastAPI) text-to-speech server on your PC. It's free, and nothing leaves your PC. With Docker, start it with `docker run -p 8880:8880 ghcr.io/remsky/kokoro-fastapi-cpu:latest`, or `ghcr.io/remsky/kokoro-fastapi-gpu:latest` with `--gpus all` on an NVIDIA card. Its page also explains how to run it without Docker. Bandit mixes two of its male voices, `am_puck(2)+am_fenrir(1)`, and raises them with `pitch = 1.12` for a smaller, scrappier sound. Your server lists its voices at `http://127.0.0.1:8880/v1/audio/voices`.
- `elevenlabs`: [ElevenLabs](https://elevenlabs.io), online. You need an API key (`elevenlabs_api_key`) and the voice id of any voice in your account (`elevenlabs_voice` in the DJ's file): one from its Voice Library, or one you make with **Voice Design**. `dj\Bandit.ini` has a Voice Design description for a gravelly, rapid-fire, sarcastic little tough guy to start from.
- `server`: any other speech server with the common OpenAI-style speech API (`POST /v1/audio/speech`), on your PC or online, with any voice it has. Many text-to-speech programs you can run yourself offer this API, as do paid services. Set `server_url` (its address; a pasted `.../v1` is fine), `server_api_key` if it needs one (sent as a bearer token) and `server_model`, and put the name of its voice in the DJ's `server_voice`. The DJ asks for WAV; MP3 and bare 24 kHz samples are read too.

Which voice you use is up to you, within the rules of the service or program that makes it. The mod doesn't come with, or make, a copy of any real person's voice. With a voice that already sounds right, set `pitch = 1` in the DJ's file.

**Privacy and cost:** with `claude`, each line sends the station's name and the two songs' titles, artists, albums and genres to Anthropic. With `elevenlabs`, each line's text goes to ElevenLabs and uses your credits. With `server`, each line's text goes to the server you set. With `lines` and `kokoro` (or a speech server on your PC), nothing leaves your PC.

| `dj.ini` key | Default | What it does |
| :--- | :--- | :--- |
| `enabled` | `1` | `0`: no DJ anywhere. |
| `writer` | `lines` | `lines` or `claude`. |
| `claude_api_key` | empty | Your Anthropic API key. Empty: the `ANTHROPIC_API_KEY` environment variable. |
| `claude_model` | `claude-opus-5-5` | The Claude model that writes. |
| `voice` | `kokoro` | `kokoro`, `elevenlabs` or `server`. |
| `kokoro_url` | `http://127.0.0.1:8880` | Your Kokoro server. |
| `elevenlabs_api_key` | empty | Your ElevenLabs API key. |
| `elevenlabs_model` | `eleven_multilingual_v2` | The ElevenLabs model that speaks. |
| `server_url` | `http://127.0.0.1:8000` | Your speech server (`voice = server`). |
| `server_api_key` | empty | Its key, if it needs one. |
| `server_model` | `tts-1` | The model name it expects. |
| `volume` | `0` | How loud the DJ is next to the music, in dB (-20 to 20). The voice is evened out first. |

| DJ file key | What it does |
| :--- | :--- |
| `name` | Shown on the wheel while it talks ("Bandit on the mic"). Empty: the file name. |
| `style` | Who it is and how it talks, for Claude. One line. |
| `line` | One thing it says. Write as many `line =` as you like. |
| `kokoro_voice` | A Kokoro voice, or a mix such as `am_puck(2)+am_fenrir(1)`. |
| `elevenlabs_voice` | The voice id of a voice in your ElevenLabs account. |
| `server_voice` | The name of one of your speech server's voices. |
| `pitch` | `1` is the voice as it is; above 1 is higher and smaller (0.5 to 2). With ElevenLabs it also talks that much faster. |
| `speed` | How fast it talks (0.5 to 2). |

**If it doesn't talk:** search `radio.log` for `dj:`. It logs each thing the DJ says, and why it stayed quiet: the Kokoro server or speech server isn't running, a key was turned down, a voice wasn't found. Keys never go into `radio.log`. Changes take effect after you restart the game. Its last few clips are in `cache\dj`.

## Listening in the game

- **Cars:** Turn off the radio to silence the music. To leave the engine and radio running when you get out, double-tap the exit button.
- **Outside playback:** Enable `play_outside_car=1` to keep hearing the car's station near it. The music fades with distance and stops at the configured range.
- **Speakers:** Tune a supported speaker or stereo to one of your stations. Its low, medium or high volume setting applies on top of the radio's volume.
- **Pausing:** Music pauses with the game. Switching apps alone doesn't pause it by default. To change that, enable **Playback → Pause when unfocused**.
- **Coming back:** the mod remembers the station you were on. If your car loads on a different station, pick yours again.

## Music sources

### Local files

Add songs or entire folders to `music`. The mod scans subfolders and picks up changes within a few seconds. New songs join the stations they match without reshuffling the songs still to come.

- **Formats:** MP3, FLAC, WAV, OGG, MP4, M4A, AAC and WMA. Windows decodes the last four. Windows N editions may need the Media Feature Pack. MP4 videos play as audio.
- **Song names:** The wheel uses the title and artist tags when available. Otherwise it shows the filename.
- **Folders for stations:** sort songs into folders (`music\Rock`, `music\Jazz\Vinyl`) and use `folder =` in a station file.
- **Music kept elsewhere:** put a Windows shortcut to that folder in `music`. Its songs play without being copied.
- **Remove a song:** Open **Sources → Local Files**, select a song, choose **Remove song** and confirm. The mod moves it to `removed-music` in your [radio folder](#where-your-files-live).
- **Undo a removal:** Move the song back into `music`. Files deleted in Explorer don't go to `removed-music`.

### Jellyfin

In the game, open **Settings → Sources** and find the **Jellyfin** section. Fill in **Server** with the address and port you open Jellyfin at in a browser, for example `http://192.168.1.20:8096`, then your **Username** and **Password**. Leave Password empty for a user without a password. Then restart the game: Jellyfin connects when the game starts. A controller can pick the characters one by one; on a keyboard you can type or paste.

Every station takes songs from Jellyfin as well as from the music folder, unless its file says `jellyfin = 0`. A station's filters work the same on both. The **Jellyfin** switch in Sources shows the connection's status, or what went wrong. The mod asks Jellyfin only for what your stations need: its library when a station takes Jellyfin songs without naming a playlist, and the playlists stations name.

The settings are kept in `jellyfin.ini` in your [radio folder](#where-your-files-live), and you can edit that file instead. The menu leaves your other lines in it as they are.

| In the game | In `jellyfin.ini` | Default | What it does |
| :--- | :--- | :--- | :--- |
| Sources → **Jellyfin** | `enabled` | On (`1`) | Off keeps your login and choices for later. |
| Sources → **Jellyfin libraries** | `library_source` | empty | Which of your Jellyfin libraries to take music from, by name as Jellyfin shows them, separated by `;`: `library_source = Music; Vinyl Rips`. Empty (or `*`) takes **every** music library. A station can narrow this further with its own `library_source =`. |
| Advanced → Jellyfin → **Max bitrate** | `max_bitrate` | `0` | Has the server convert songs above this many kbit/s to MP3 (32 to 320). `0` plays them as they are. |
| Advanced → Jellyfin → **Cache size** | `cache_mb` | `2048` | Limits the song cache in `cache\jellyfin`, in MiB. |
| Advanced → Jellyfin → **API key** | `api_key` | empty | Logs in with an API key (**Dashboard → API Keys**) instead of the password. Username still picks whose music and playlists play. |

**Libraries:** with `library_source` empty the mod reads every library Jellyfin marks as music (and mixed or untyped ones). A library you name is read whatever its type, so you can also take the audio of, say, a *Concerts* library. A name that doesn't exist is logged with the names that do. Older `jellyfin.ini` keys from version 1.9.5 (`library`, `shuffle`, `playlist`) are ignored now: station files decide what plays.

**Your login:** The mod sends the password only to log in, once per game start, and then uses the token Jellyfin gives it; it appears in Jellyfin's **Dashboard → Devices** as *GTA6 Custom Radio* on *GTA VI*. It doesn't write your username, password, API key or token to `radio.log`, and the menu shows the password and API key as stars. The password is readable in `jellyfin.ini`, so **keep that file private**. Outside your home network, use an `https://` address: on plain `http://`, others on the way can read the password. Windows must trust the server's certificate.

**If it doesn't play:** Check the status under the **Jellyfin** switch in Sources, or search `radio.log` for `jellyfin:`. If the server is off, the mod tries again every 30 seconds while the game and your local music keep working. After a wrong username or password it stops until you restart: Jellyfin locks an account after a few wrong passwords.

Formats the mod can't play, such as Opus, are converted to MP3 by the server. The user needs **Allow audio playback that requires transcoding** in Jellyfin's user settings for that.

## Controls

These are the defaults for a fresh install (`controls_preset=custom`). Updates keep your existing bindings. The wheel shows your assigned shortcuts. A dash means unassigned. The Custom on/off shortcut and controller shortcuts for when the wheel is closed start unassigned.

| Action | Keyboard | Xbox | PlayStation |
| :--- | :--- | :--- | :--- |
| Next / previous song | End / Home | D-pad ↑ / ↓ | D-pad ↑ / ↓ |
| Play / pause | Pause | — | — |
| Rewind / fast-forward | U / O | LT / RT | L2 / R2 |
| Volume down / up | `-` / `=` | B / Y | Circle / Triangle |
| Next station | Page Down | X | Square |
| Previous station | Page Up | — | — |

**Keyboard:** Only seeking requires the wheel or a supported speaker screen. Song shortcuts work when one of your stations plays nearby. Volume keys always adjust your stations. The station shortcuts switch stations only with `mode=hotkey` or `mode=radio_off`; with your stations on the wheel, pick them there.

**Controller:** Use the listed buttons with the wheel or speaker screen open. Volume buttons adjust your stations or the built-in stations separately, five points per press by default. For optional shortcuts with the wheel closed, see **Advanced → Controller - Anytime**.

DualSense, DualSense Edge and DualShock 4 work directly without DSX or DS4Windows. If your controller appears as an Xbox device, choose PlayStation under **Appearance → Controller icons**. This only changes the prompts.

**Previous song:** This restarts the current song once you're more than three seconds in. Press again near the beginning to go back a song.

**Seeking:** With one of your stations playing, release the accelerator or brake before using the triggers. A light press or a keyboard step moves one second. A full press moves five seconds by default. Adjust **Seek step** under **Controls → Controller - Radio wheel**. Hold to repeat.

**Rebinding:** Select the action under **Controls** or **Advanced → Controller - Anytime**. Choose **Change key** or **Change button**, release the controls, then press your new key or button combination. Review it and choose **Save**. Don't include the button that opens the wheel in a wheel binding.

### Controls presets

Choose **Controls preset** at the top of **Settings → Controls** (or set `controls_preset` in `radio.ini`) to replace every shortcut with one clean layout, then **restart the game**. The menu reminds you when you save.

| Value | What you get |
| :--- | :--- |
| `custom` | The default. Your own bindings from the menu or the `key_` and `pad_` lines. |
| `auto` | The keyboard keys and the controller buttons below, all at once. The controls box shows the device you used last and switches as soon as you change device. |
| `xbox` / `dualsense` | Controller buttons only, with Xbox or PlayStation names. |
| `keyboard` | Keyboard keys only. The controls box and seek bar show no controller buttons. |

The controller layout suits the game's **hold D-pad Left** radio wheel. Everything sits under your right thumb, leaving the D-pad, bumpers (stations) and A / Cross (radio on and off) to the game:

| Action on the open wheel or speaker screen | Xbox | PlayStation | Keyboard |
| :--- | :--- | :--- | :--- |
| Next / previous song | Tap Menu / View | Tap Options / Create | `=` / `-` |
| Next / previous station | Hold Menu / View for 4 s | Hold Options / Create for 4 s | `.` / `,` |
| Play / pause | Hold RS for 2 s | Hold R3 for 2 s | P |
| Repeat song | Hold X for 2 s | Hold Square for 2 s | `[` |
| Volume up / down | Y / B | Triangle / Circle | `0` / `9` |
| Fast-forward / rewind | RT / LT | R2 / L2 | O / U |

The keyboard keys work without opening the wheel and fit any keyboard, including 60% ones without Pause, Home, End or Page keys. Songs and stations use GTA V's song and station keys. Repeat sits on `[`, right next to **P**. Repeat has its own button on controllers too, so it never shares R3 with play / pause. Shuffle and Custom on/off are never set by a preset: assign your own keys or buttons for them at any time. The anytime Repeat shortcuts (`pad_repeat`, `key_repeat`) are only yours with the **Custom** preset; a preset sets them itself.

A tap changes the song when you let go, so holding never also skips. Change the hold times under **Controls → Controller - Radio wheel**; the controls box shows them, for example **Next station (hold 4s)**. Holds work in a car and on foot, with headphones or at a speaker. While a preset is set, the menu shows its bindings greyed out; choose **Custom** to change them. Shuffle and Custom on/off stay editable. See [Controls presets](SETTINGS.md#controls-presets) for details.

## In-game settings

Open **Pause → Custom Radio Settings**, directly below **Settings**. There's no separate gameplay shortcut. Highlight a setting to see its default and when changes take effect.

| I want to… | What to change |
| :--- | :--- |
| Match the other stations' volume | In **Playback**, start with Custom at **90%** and built-in stations at **100%**. With game audio, these are roughly equal. It varies by song. The two levels save separately. |
| Play songs in order | Turn off **Playback → Shuffle**, or put `shuffle = 0` in one station's file. The shuffle shortcut only changes the current session. |
| Repeat a song | Hold **R3** on the radio wheel for 2 seconds while the song plays (**X** on Xbox, **Square** on PlayStation or `[` on keyboard with a controls preset); hold again to stop. **Playback → Repeat times** sets how many more times it plays (0 = until you stop it). If play / pause is also on R3, a quick press plays or pauses. |
| Play music kept in another folder | Put a Windows shortcut to that folder in the `music` folder. Its songs play without being copied. |
| Carry on after a restart | Turn on **Sources → Remember song position**. When the game starts again, your station plays the song you were on, from where you left it, for the music folder and Jellyfin. |
| Resume where I left off when tuning back in | Turn off **Playback → Radio Clock**. By default, a station keeps moving while you're tuned away or out of range. Pausing stops the clock. |
| Even out quiet and loud songs | **Playback → Even out song volume** is on by default. The mod uses ReplayGain tags or measures the track. Adjust the target under **Advanced → Audio**. Changes start with the next song. |
| Hear your station in other cars | With game audio on, set **World → Genre filter** to **Any taste**, then adjust **Custom Radio chance**. At 10%, about one in ten eligible station choices is your first station (the one with the lowest `order`). Fixed stations and radios already playing don't change. Choose **Off** to stop new picks. For different chances in cars and in places (shops, bars, clubs), set `car_share` and `place_share` in `radio.ini`. |
| Rename a station | In **Sources → Stations**, select the station and change **Name**, then restart the game. Or change `name =` in its file. |
| See the lyrics | Turn on **Appearance → Show lyrics**. The current synced line of the song playing shows at the bottom of the screen. |

Sliders and switches save automatically. Choose **Save** for text, exact numbers and bindings. **Restore default** resets one setting. **Restore all** resets only the current tab. Both act immediately and leave your music, stations and Jellyfin login alone.

See the [menu guide](docs/pause-row.md) for editing and the [settings reference](SETTINGS.md) for every option, including INI-only settings. Restart after editing `radio.ini` directly.

### Lyrics

**Appearance → Show lyrics** (off by default) shows the current synced line of the song playing on your station at the bottom of the screen (one line). Lyrics come from [LRCLIB](https://lrclib.net) and are cached in the `lyrics` folder beside `radio.ini`: the first play of a song needs internet, and a song without synced lyrics shows nothing.

The line is drawn in its own click-through window, so it stays out of the game's own recordings and screenshots. It shows while one of your stations plays in a vehicle.

More options are in `radio.ini` (restart after editing):

- `lyrics_x`, `lyrics_y`: horizontal position and top edge, as fractions of the window (0.5 is the centre).
- `lyrics_size`: text height as a fraction of the window height.
- `lyrics_color`, `lyrics_bg`: `RRGGBB` or `RRGGBBAA`; an alpha of `00` in `lyrics_bg` draws no bar.
- `lyrics_shadow`, `lyrics_italic`, `lyrics_weight`: drop shadow, slant and thickness (100–900).
- `lyrics_note`: the music note before the line; `lyrics_track`: `Title|Artist: ` before it, limited by `lyrics_title_chars` and `lyrics_artist_chars`.
- `lyrics_font`: font face name; empty uses Segoe UI for Latin text and Microsoft YaHei UI for other scripts.
- `lyrics_offset_ms`: negative shows the lyrics sooner, positive later, for players that report their position late.
- `lyrics_max_chars`: cut longer lines (0 = no limit).

### Default logo

Stations without their own [logo](#station-logos) show the default one. The **CUSTOM** artwork is built in. Put a square `logo.png` (ideally 256 × 256) beside `radio.ini` and restart to use your own. To restore the artwork, move your image out, keep `custom_logo=logo.png` and `station_icon=-1`, then restart. Leave `custom_logo=` empty to use the game's icon instead.

### Fonts and button icons

Open `radio-menu-theme` in the radio folder. Replace `body.ttf` or `heading.ttf`, or swap individual PNGs in `prompts` using the [same filenames](src/menu_prompts.hpp). Restart the game. The installer fills in missing files without replacing your overrides. The fonts aren't installed in Windows. If the theme doesn't load, the mod has fallback fonts and button graphics.

## Install or update

Close the game. On the **first screen**, choose **[1] Install / Update**. Select the folder containing your runner executable, paste the path or press **B** to browse. You can also drag the folder or executable onto the installer. For Larp, the parent folder works too.

- **ZIP (this edition):** Installs the radio version you extracted. Keep the installer beside `plugins` and `SOURCE.txt`.
- **Installer on its own:** Downloads the latest release of the **original** mod, not this edition. Don't use it for the Stations edition.

Neither updates the radio in the background. Updates keep your settings, bindings, music, stations, station logos and `logo.png`. Coming from the original mod? Your `radio.ini`, `jellyfin.ini` and music stay; settings for the removed services are no longer used, and your old `youtube.txt`, `plex.txt` and `subsonic.ini` are left alone. To go back, install the original mod over this one.

### Which VISE option should I pick?

VISE loads the mod. On standalone runners, the **second prompt** lets you choose:

| Choose | What happens |
| :--- | :--- |
| **1 · VISE and Custom Radio** | Checks for the latest VISE release and installs or updates it if needed, then installs the radio. If you already turned off the overlay, setup asks before enabling it. |
| **2 · Custom Radio only** | Installs the radio without changing VISE, its settings or input plugins. Choose this to keep a working version. |
| **0 · Cancel** | Stops before changing files. |

After **1**, setup asks whether to **also install Kerosene**, the mod menu. The answer is **no** unless you type **y**. Say yes to use Kerosene and Custom Radio together: VISE installs Kerosene and runs it itself, so you start the game the usual way and both load. Kerosene opens with **F4** and VISE Menu with **Insert**.

> **Already installed Kerosene with its own installer?** It replaces VISE's loader (`xinput1_4.dll`) with ViceHook's, so VISE and Custom Radio stop loading. Run this installer again: it notices, offers to put VISE's loader back (Kerosene's installer keeps it in `Kerosene-backup`), and can install Kerosene through VISE instead.

**Enter** chooses 2 if the installer finds any signs of VISE, even an incomplete installation. Otherwise it chooses 1. If you see **No complete VISE install detected**, choose **1** to install VISE unless your runner provides its own compatible loader.

Custom Radio has been tested with **VISE 0.4.0, 0.5.0, 0.5.2, 0.6.2, 0.7.1, 0.8.0, 0.9.0 and 0.9.1**. The newest, 0.9.1, is recommended. **Update Custom Radio before VISE, or both together:** Custom Radio 1.9.2 and older can't open their settings on VISE 0.9. If one of these is already working, choose **2** to update just the radio. Other versions may work. If setup reports an incompatible interface, the radio won't load with that version.

<details>
<summary>Command-line installs</summary>

Replace `C:\Games\Larp` with your runner folder. The first command requests both components without prompting. The second leaves VISE alone.

```bat
Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp"
Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp" /skipvise
Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp" /kerosene
```

The third also installs Kerosene through VISE.

</details>

### Runner compatibility

Windows is the tested platform. The installer recognizes `larp.exe` (including CNF-Larp), `larpslop.exe`, `vodka.exe`, `vesper.exe`, `victory.exe`, `foxhound.exe`, `darner.exe`, `oceandrive.exe` and SHADDER (`engine-v4\shadder-v4-engine.exe`; pick the SHADDER folder or `engine-v4`). Detection doesn't guarantee every build works. On Nerr, check for an existing input loader before agreeing to replace it.

### Frontier

Turn off **Custom Radio** in the launcher but leave the integrated host on. Select the runner folder, not `script-host`. The installer uses the built-in host. If its folders are missing, repair Frontier first. Don't install a second VISE. Uninstall the external radio before re-enabling the built-in one.

### Where your files live

| Setup | Radio folder |
| :--- | :--- |
| Standalone | `<runner EXE folder>\plugins\gta6-custom-radio\` |
| Frontier | `<runner>\bin\script-host\gta6-custom-radio\` |

Larp usually keeps its executable in `bin`. If `vodka.exe` is in the main folder, look for `plugins` right there.

**Back up** `music`, `removed-music`, `stations`, `dj`, `radio.ini`, `jellyfin.ini`, `dj.ini`, `logo.png` and any custom theme files before moving installations.

<details>
<summary>Free up space or reset saved playback</summary>

Close the game first.

- `cache\jellyfin` holds Jellyfin songs that already played. The mod downloads them again when needed.
- `cache\dj` holds the DJ's last few clips. The mod makes new ones as it goes.
- `cache\tags.txt` remembers the tags of your local songs. Deleting it makes the mod read them again.
- Folders left by the original mod (`cache\plex`, `cache\subsonic` and `tools`) aren't used by this edition: you can delete them.
- `loudness.txt` stores measurements. Deleting it makes the mod measure songs again.
- `state.ini` remembers the last station. Remove it only to forget that choice.

</details>

### Uninstall

Close the game and choose **[2] Uninstall** on the **first** installer screen. Answer **No** to **“Delete that folder too?”** to keep your songs, settings, stations and recoverable tracks. VISE stays installed. Frontier keeps its shared profile.

<details>
<summary>Manual install, update and removal on standalone runners</summary>

Install [VISE](https://github.com/letilav0/VISE/releases/latest) first. For a new installation, copy the extracted `plugins` folder next to the runner EXE. Remove any old `gta6-fm.asi` before starting. The new radio won't load alongside it.

To update, replace `gta6-custom-radio.asi` in `plugins` and both `custom-index.lsix` and `dj-index.lsix` in the radio folder. Copy `fonts` and `radio-menu-theme` without overwriting personal files. Keep your own `radio.ini`, `jellyfin.ini` and `stations` folder.

To remove the mod by hand, delete only `plugins\gta6-custom-radio.asi`.

</details>

## FAQ

**Can I add music while playing?** Yes. Add files to `music`: they join their stations within a few seconds. New or changed station files, station logos and Jellyfin settings need a restart.

**How many stations can I have?** 12 on the wheel. You can keep more files and switch them with `enabled =`.

**Can a song be on two stations?** Yes, it plays on every station it matches.

**Can I use my own logo?** Yes. Give each station a picture with the same name as its file, or put `logo.png` next to `radio.ini` for all of them. See [Station logos](#station-logos).

**Where did YouTube, Spotify, Plex and Subsonic go?** This edition plays local music and Jellyfin only. Install the [original mod](https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/tree/main) for those.

**Will an update delete my music or settings?** No. Use **Install / Update**, not Uninstall.

**Can I keep my VISE version?** Yes. Choose **Custom Radio only** at the second prompt. You still need a compatible loader.

## Troubleshooting

| Symptom | Check first |
| :--- | :--- |
| No `radio.log` | Check the [radio folder](#where-your-files-live) for the runner you actually launched. On standalone setups, `gta6-custom-radio.asi` goes in `plugins`, beside the radio folder. Check `vise.log` for loading errors. |
| `abi_mismatch` in `vise.log` | Using Custom Radio 1.7.0 with VISE 0.4.0? Update the radio to 1.7.1 or newer. Otherwise check the VISE version your runner loaded. |
| No settings row | On VISE 0.5.0, update Custom Radio to 1.7.3 or newer and let your save finish loading. If the row is still missing, pause and look for **Custom Radio Settings** at the lower left. Click it or press **F7**: it opens with the keyboard in it (arrows to move, Left / Right to change, Enter to select, Tab between parts, F7 or Esc to go back). Try borderless mode if you can't see it. |
| **Custom Radio Settings** opens the normal Settings, or nothing | Custom Radio 1.9.2 or older with VISE 0.9. Update Custom Radio. |
| HUD text is small or in a plain font | Custom Radio 1.9.2 or older with VISE 0.5 or newer. Update Custom Radio. |
| Your stations aren't on the wheel | Get out of the car and back in. Check `wheel:` and `custom-radio:` lines in `radio.log` and look for an old `gta6-fm.asi`. Is the file in `stations`, ending in `.ini`, with `enabled = 1`? Did you restart the game? |
| Only some stations are on the wheel | 12 at most: `radio.log` names the ones left out. Lower `order` puts a station first. |
| A station is silent | Search `radio.log` for its name: it shows how many songs it found and any line it didn't understand. Check its filters, and that its songs have the tags you filter on (Windows Explorer → Properties → Details). |
| A station has the wrong logo, or none | Is the picture in `stations`, named like the file (or as `icon =` says)? A picture saved without an extension is found too. `radio.log` says which picture each station shows (`station '...' has no icon` means it found none), and its `logo:` lines say whether VISE took it. If your stations show the Thrillbilly logo (the game station they are copied from) instead of the CUSTOM one, logos aren't reaching the wheel at all: the `logo:` lines say why, and `vise.log` (beside `vise_core.dll`) has VISE's side on its `game ui: picture asset override` line. |
| No sound | Check the station, the radio volume and the game's Media volume. For a speaker, also check its own volume. |
| No local songs | Put a supported song in the active profile's `music` folder. Wait a few seconds and refresh **Sources → Local Files**. |
| Two songs playing at once | With game audio, check both `.lsix` files match game version 1.0.2.1. With the mod's own player, check `silence_clone=1`. A brief note at the start is a [known limitation](#known-limitations). |
| Black screen while loading | Close the game, try `custom_text=0` in `radio.ini` and restart. This disables custom station text. |
| Jellyfin songs don't play | See the status under **Sources → Jellyfin** and `jellyfin:` lines in `radio.log`. Check `library_source` names against your Jellyfin libraries. |
| Missing progress bar or legend | In **Appearance**, check **Show progress bar** and **Show radio controls**. Check `enable_overlay` in `vise.ini`. With `enable_overlay=true`, the mod can draw through VISE. If it uses a separate window instead, try borderless or windowed mode. Game-only recordings may miss that window. Check `radio HUD:` in the log. |
| Wrong buttons or missing icons | Check your bindings, `controls_preset` in `radio.ini` and **Appearance → Controller icons**. Use the full installer to restore missing theme files. |
| Can't rebind in the menu | A controls preset owns every binding. Set **Controls → Controls preset** to **Custom** and restart. |
| New settings are missing from `radio.ini`, or no `stations` folder | The mod adds them when it starts. If they're still missing, the installer ran on its own and fetched the original mod instead of the build you extracted. Run it from the extracted folder, beside `plugins` and `SOURCE.txt`. |
| Inputs happen twice | If Larp or Vodka already handles keyboard input, close the game, rename `plugins\vise-mnk.asi` to `vise-mnk.asi.off` and restart. Rename it back to undo. |

### Reporting a problem

**Save the logs before restarting.** In the radio folder, `radio.log` covers the current run and `radio.log.1` keeps the previous non-empty log. Another restart can replace it. If there's no radio log, send `vise.log` from beside your standalone runner executable.

This edition is a fork, so please don't report its problems to the original mod's authors. When you describe a problem, include your runner, VISE and radio versions, the station file, steps and symptoms. For missing or overlapping UI, include a screenshot and HUD size. Remove private details. Never post `jellyfin.ini` or tokens.

## Known limitations

- The radio indexes target GTA VI **1.0.2.1**. Other game revisions may not work.
- **Several stations on the wheel are new in this edition and haven't been tested in the game yet.** Each station is a copy of an idle station of the game's wheel, added after the game's own stations. If the wheel misbehaves, `radio.log` has `wheel:` lines saying what happened; try fewer stations (`enabled = 0`) and report it.
- Other drivers, shops and clubs only pick your first station.
- [Linux and Proton support](https://github.com/kunaiss/GTA-6-Custom-Radio-Station/issues/33) is incomplete. Switching apps can behave differently.
- Some players report [brief cuts](https://github.com/kunaiss/GTA-6-Custom-Radio-Station/issues/30) or crackling. We're investigating.
- You may hear a moment of the original song before your station takes over. Nearby Back Country radios can lose DJ lines or swap audio with your stations when both play the same recording.
- Linked music folders support playback but not in-game removal.
- Some runners need the alternate settings panel instead of the native pause menu.
- Controller wheel controls need D-pad Left held down. The game's single-press radio wheel option isn't supported for them yet.

<details>
<summary>Technical notes, building from source and licenses</summary>

## Technical notes

VISE loads the plugin without modifying the game's files. Game audio uses the `.lsix` indexes to recognize radio songs and DJ recordings. The indexes contain fingerprints, not audio. The pause menu uses the game's widgets when available. The wheel display uses VISE's drawing callbacks or a separate click-through window.

## Building from source

Use Visual Studio 2022 with C++ and the Windows SDK, CMake 3.24+ and stable Rust with Cargo for `x86_64-pc-windows-msvc`. From the repository root:

```bat
git clone --branch v0.4.0 --depth 1 https://github.com/letilav0/VISE vise-sdk-src
cmake -S . -B build -A x64 -DVISE_ROOT=vise-sdk-src
cmake --build build --config Release
```

Output: `build\modules\Release\gta6-custom-radio.asi`. The release build uses the newest VISE SDK (0.9.1, ABI 1.10) but still loads on hosts back to ABI 1.1 (VISE 0.4.0): it checks for the 1.1 table itself and uses newer host functions only when the host has them. CI runs offline pause menu tests against VISE 0.4.0 and 0.6.2. Those tests don't cover future VISE versions.

See the [native settings adapter license](third_party/radio-native/LICENSE) (GPL-3.0-or-later), [MinHook license](third_party/minhook/LICENSE.txt) and [release data generators](tools/README.md). The original GTA6-FM is provided as-is for educational and personal use.

</details>

## Credits

This mod is a PC/VISE port of **GTA6-FM** by **mastersword64**, originally a PS5 mod:
https://github.com/mastersword64/GTA6-FM

It's built on his work: the idea, the radio-wheel approach and the music player design all come
from GTA6-FM. The audio decoders (dr_mp3, dr_flac,
dr_wav by David Reid, stb_vorbis by Sean Barrett) come with his project.
It runs on **VISE** by letilav0: https://github.com/letilav0/VISE

### This edition

The Stations edition (several stations on the wheel, station files, station logos, Jellyfin `library_source`) was written for this fork. [slopcast](https://github.com/isidrosantiago/slopcast) by isidrosantiago helped with ideas: its notes on how the game's radio wheel keeps its stations, names and logos showed what to look for. No slopcast code is in this mod.

### Contributors

| | Contribution |
| :--- | :--- |
| [mastersword64](https://github.com/mastersword64) | [GTA6-FM](https://github.com/mastersword64/GTA6-FM): the original PS5 mod this is built on |
| [letilav0](https://github.com/letilav0) | [VISE](https://github.com/letilav0/VISE): the script extender and SDK the mod runs on |
| [kunaiss](https://github.com/kunaiss) | GTA6 Custom Radio: the PC/VISE port |
| [gcardoso93](https://github.com/gcardoso93) | Song title and artist on the radio wheel, the fix for a crash after loading a save, and YouTube songs that aren't downloaded yet playing again (HTTP 403), with a faster start and scrubbing |
| [Switchbladd](https://github.com/Switchbladd) | **Settings:** The native Custom Radio Settings menu, control remapping, custom station logos and the settings guide.<br>**Controls and HUD:** Direct PlayStation support, skipping and seeking on the radio wheel and speakers, the controls legend, updated Now Playing panel and progress bar, HUD positioning, button icons and Cyrillic fonts.<br>**Music library:** Managing local files and YouTube links in-game, adding music or removing the current song during playback, Radio Clock, remembering the selected playlist and preserving queue order.<br>**Audio:** Routing music (including Spotify) through the game, world radios and speakers (`world_genre`), WMA support, the `music_boost` limiter, the volume curve, saved volume levels and fixes for the Spotify mixer and web player.<br>**Compatibility:** VISE 0.4.0 and 0.5.0 support, optional VISE updates in the installer, upgrade safeguards and automated compatibility tests. |
| [JaredWogan](https://github.com/JaredWogan) | In-game audio on runners that decode sound on their own threads, such as vodka |
| [Mbappinho](https://github.com/Mbappinho) | The fix for a crash when a media player hands back an empty session |
