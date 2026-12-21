GTA6 CUSTOM RADIO: STATIONS EDITION
===================================

Put your own radio stations on GTA VI's radio wheel, as many as 12, each with
its own name and logo. A station is one small text file: say which songs it
plays by title, artist, album, genre, folder or Jellyfin playlist, and it plays
them. The songs come from your music folder and from your Jellyfin server.

This is a fork of GTA6 Custom Radio 1.9.5 (the multi-station branch). It plays
local music and Jellyfin only: YouTube, YouTube Music, SoundCloud, Spotify,
Apple Music, TIDAL, Plex, Subsonic and internet radio are taken out. It
replaces the original mod (same plugin, same folder): install one or the other.

QUICK START
-----------

For GTA VI 1.0.2.1 on Windows with a VISE-compatible runner. Using Frontier? Read
the Frontier setup instructions first.

1. Close the game. Extract the whole ZIP outside your game and runner folders.
   Keep plugins and SOURCE.txt next to Install-GTA6-Custom-Radio.cmd. Run that
   file from the extracted folder. (The installer on its own, without the files
   next to it, installs the original mod instead.)
2. Choose [1] Install / Update and select your runner folder. At the VISE prompt,
   choose 1 for a fresh install or 2 to keep a working VISE.
3. Add music: put songs in the music folder of your radio folder, or set up
   Jellyfin (see below).
4. Start the game once. It makes a stations folder with Custom.ini (every song,
   on the wheel) and four examples that are off. Get in a car and pick Custom on
   the radio wheel.
5. Make your own stations: open Pause > Custom Radio Settings > Sources >
   Stations, choose New Station, pick its songs, name and logo, and restart the
   game. See STATIONS.

STATIONS
--------

Every .ini file in the stations folder (beside radio.ini) is one station, with
its own place on the radio wheel. Make and change them in the game's Stations
menu (see STATIONS MENU below), or edit the files with Notepad. Then restart the
game: stations are read when the game starts. New songs in the music folder
join the stations they belong to within a few seconds, without a restart.

  ; stations\Rock Radio.ini
  name = Rock Radio
  genre = Rock; Metal; Punk
  exclude_genre = Pop Rock

Save that as Rock Radio.ini, put Rock Radio.png next to it, restart, and Rock
Radio is on the wheel with that logo, playing every rock, metal and punk song
you have, except pop rock.

name              its name on the wheel (empty: the file name)
icon              its logo: a picture in the stations folder (empty: a picture
                  named like the file, e.g. Rock Radio.png). See STATION LOGOS.
enabled           1 = on the wheel (default), 0 = keep the file but leave it off
order             its place among your stations: lower first (same: by file name)
shuffle           1 random order, 0 in order, empty = Playback > Shuffle
local             1 = songs from the music folder (default), 0 = none
jellyfin          1 = songs from Jellyfin when it's set up (default), 0 = none
folder            only songs in these folders of the music folder (and the
                  folders inside them), e.g. folder = Rock; Old\Sixties
jellyfin_playlist only songs in these Jellyfin playlists, by name (empty: the
                  whole Jellyfin library)
library_source    only Jellyfin library songs from these Jellyfin libraries, by
                  name (empty: every library jellyfin.ini reads). Playlists are
                  taken as they are.
title, artist, album, genre
                  only songs that match (see below)
exclude_title, exclude_artist, exclude_album, exclude_genre
                  songs that match are taken off again
match             contains (default) or exact: a value has to be the whole field
dj                a DJ that talks between songs (preview): a file in the dj
                  folder, e.g. dj = Bandit. See DJ (PREVIEW).
dj_every          the DJ talks after the first song, then after every this
                  many songs (default 3, 1 to 50)

How songs are chosen:

- Several values in one key are separated by ; and any one of them is enough:
  artist = Daft Punk; Justice plays both. A key may also be on several lines.
- Several keys must all match: genre = Jazz with folder = Vinyl plays only jazz
  from the Vinyl folder.
- Leave a key empty to not filter on it. A station with no filters plays every
  song from its sources.
- Case doesn't matter, and a value matches anywhere in the field: rock matches
  Indie Rock and Rock and Roll. With match = exact it doesn't.
- * and ? are wildcards for the whole field: title = The * matches titles that
  start with "The ".
- artist matches each of a song's artists on its own, so artist = Rihanna also
  finds "Calvin Harris, Rihanna". Jellyfin songs match their album artist too; a
  local file uses its album artist only when it has no artist tag.
- Local songs use their tags: title, artist, album and genre. A song without a
  title tag goes by its file name. ID3 genre numbers like (17) count as their
  names (Rock). Jellyfin songs use what Jellyfin knows about them.
- A song that's on several stations plays on each of them.

The game writes four examples into the stations folder, switched off (set
enabled = 1 to try one): Example - Rock Radio (genres), Example - Holiday Hits
(words in the title), Example - French Touch (two artists, match = exact, one
folder) and Example - Road Trip (one Jellyfin playlist, in its own order).

Tuning in: each station is its own slot on the radio wheel. Speakers and
stereos you tune to one of your stations play that station. Other drivers and
shops (World radios) only ever pick your first station, the one with the
lowest order.

Good to know:

- At most 12 stations go on the wheel. With more enabled files than that, the
  ones that come last in wheel order are left out, and radio.log names them.
- With no station enabled, the wheel gets one Custom station with all your
  music, so the radio is never empty.
- A station whose songs aren't found yet (Jellyfin still connecting) shows
  "Finding this station's songs..."; one with no matching songs stays silent.
  radio.log lists each station with its number of songs, and any line in its
  file it didn't understand.
- The station keys (Next / Previous station) don't switch stations while your
  stations are on the wheel: pick them on the wheel. With mode=hotkey or
  mode=radio_off in radio.ini, your stations aren't on the wheel and those keys
  switch between them.
- Reading tags is quick after the first time: the mod keeps what it read in
  cache\tags.txt.

STATIONS MENU
-------------

Pause > Custom Radio Settings > Sources > Stations lists every station file, in
wheel order, the ones that are off too.

- Open Stations Folder opens the folder in Explorer, for logo pictures and the
  files themselves.
- New Station makes New Station.ini with every song, after your other stations
  on the wheel, and opens it.
- Select a station to change it. Each row is one key of its file: On the wheel
  (enabled), Name, Logo (icon), Shuffle, Music folder (local), Folders,
  Jellyfin, Jellyfin playlists, Jellyfin libraries (library_source), Title,
  Artist, Album, Genre, the four Leave out rows (exclude_...), Matching (match),
  Place on the wheel (order), DJ (dj) and DJ talks every (dj_every).
- Logo says which picture the station shows, or that it has none and shows the
  default logo.
- Separate several values with ;, as in the file. An empty row doesn't filter:
  Any, None, All or Whole library.
- Remove Station... moves the station's file to stations\removed after you
  confirm. To bring it back, move the file back to the stations folder.

The menu changes only the line it saves and keeps your comments and other
lines. If the file was changed outside the menu while it was open, nothing is
saved: back out, select the station again and redo the change. Changes take
effect after you restart the game. The file name doesn't change when you rename
a station: rename the file in Explorer if you want to.

STATION LOGOS
-------------

- Put a picture with the same name as the station file next to it: Rock
  Radio.png for Rock Radio.ini.
- Or name a picture with icon = rock-logo.jpg. It's looked for in the stations
  folder, then beside radio.ini. A subfolder (icon = logos\rock.png) or a full
  path (icon = D:\Pictures\rock.png) works too, and without an extension
  (icon = rock) any picture of that name does.
- PNG, JPG, BMP, GIF, TIFF and WebP all work.
- Use a square picture, ideally 256 x 256. A picture that isn't square is cut
  square from the middle.
- A station without its own picture shows the default logo: logo.png beside
  radio.ini if you have one (custom_logo= in radio.ini), otherwise the built-in
  CUSTOM artwork.

Logos need VISE 0.4 or later. VISE keeps 16 pictures for all the mods it runs,
and each station logo takes one, so with other picture-heavy mods some logos may
not show; the station then shows the default logo and radio.log says so.
Restart after changing a picture.

If a logo doesn't show, search radio.log for "logo:" and for the station's
name. It says which picture each station uses (or why it has none), and
"station 2's logo is ready" once VISE has it. A station keeps the default
logo until then.

Pictures reach the wheel through VISE's picture override. radio.log repeats
what VISE says about it ("logo: VISE's pictures: ready, its picture override
for the wheel: ready"). When it isn't on, every station shows the default logo
and radio.log says so. VISE's own log, vise.log beside vise_core.dll, then says
why on its "game ui: picture asset override" line; a newer VISE may fix it.

DJ (PREVIEW)
------------

A DJ can talk between the songs of any station: it reacts to the song that
just played and introduces the next one, in character. This is a preview: it
works, but it hasn't had much testing in the game yet.

Give a station a DJ: add dj = Bandit to its file, or use Stations > (the
station) > DJ. The DJ talks after the first song, then after every 3 songs
(dj_every). It only talks when a song ends by itself. Skipping a song skips the
DJ, and pressing Next while it talks goes straight to the next song.

Bandit comes with the mod: an original wisecracking raccoon who runs a pirate
station out of a van full of stolen gear. His file, dj\Bandit.ini, holds his
name, how he talks, his lines and his voice. Copy it to make your own DJ:
dj\Rex.ini is dj = Rex.

What it says (writer in dj.ini):

- lines (default): one of its lines with the songs filled in. Free, offline.
  A line can use {title}, {artist}, {album} and {genre} (the song that played),
  {next_title}, {next_artist}, {next_album}, {next_genre}, {station} and {dj}.
- claude: Claude writes each one fresh. Put an Anthropic API key in
  claude_api_key, or set the ANTHROPIC_API_KEY environment variable. It uses
  Claude Opus 5.5 (claude_model) and costs about half a US cent a line. When
  Claude's safety checks decline a line, another Claude model writes it
  instead; when Claude can't be reached, the DJ says one of its lines.

Its voice (voice in dj.ini; Windows' built-in voices aren't used):

- kokoro (default): a Kokoro text-to-speech server on your PC, free, nothing
  leaves your PC. With Docker:
    docker run -p 8880:8880 ghcr.io/remsky/kokoro-fastapi-cpu:latest
  or ghcr.io/remsky/kokoro-fastapi-gpu:latest with --gpus all on an NVIDIA
  card. See github.com/remsky/Kokoro-FastAPI to run it without Docker. Bandit
  mixes two of its voices, am_puck(2)+am_fenrir(1), raised with pitch = 1.12.
- elevenlabs: ElevenLabs, online. Put your API key in elevenlabs_api_key and
  the voice id of any voice in your account in the DJ's elevenlabs_voice: one
  from its Voice Library, or one you make with Voice Design. dj\Bandit.ini has
  a Voice Design description to start from.
- server: any other speech server with the common OpenAI-style speech API
  (POST /v1/audio/speech), on your PC or online, with any voice it has. Set
  server_url, server_api_key (if it needs one) and server_model in dj.ini, and
  the name of its voice in the DJ's server_voice.

Which voice you use is up to you, within the rules of the service or program
that makes it. The mod doesn't come with, or make, a copy of any real person's
voice. With a voice that already sounds right, set pitch = 1.

With claude, each line sends the station's name and the two songs' titles,
artists, albums and genres to Anthropic. With elevenlabs, each line's text goes
to ElevenLabs and uses your credits. With server, it goes to the server you
set. With lines and kokoro, nothing leaves your PC.

dj.ini: enabled (1; 0 = no DJ anywhere), writer, claude_api_key, claude_model,
voice, kokoro_url (http://127.0.0.1:8880), elevenlabs_api_key,
elevenlabs_model (eleven_multilingual_v2), server_url (http://127.0.0.1:8000),
server_api_key, server_model (tts-1), volume (dB next to the music, -20 to
20). A DJ's file: name, style (who it is, for Claude), line (one per thing it
says), kokoro_voice, elevenlabs_voice, server_voice, pitch (0.5 to 2), speed
(0.5 to 2).

If it doesn't talk, search radio.log for "dj:": it logs what the DJ says and
why it stayed quiet (the Kokoro server isn't running, a key was turned down, a
voice wasn't found). Changes take effect after you restart the game.

LISTENING IN THE GAME
---------------------

- Cars: Turn off the radio to silence the music. To leave the engine and radio
  running when you get out, double-tap the exit button.
- Outside playback: play_outside_car=1 keeps the car's station playing near it.
- Speakers: Tune a supported speaker or stereo to one of your stations. Its low,
  medium or high volume setting applies on top of the radio's volume.
- Pausing: Music pauses with the game. Switching apps alone doesn't pause it by
  default. To change that, enable Playback > Pause when unfocused.
- Coming back: the mod remembers the station you were on. If your car loads on a
  different station, pick yours again.

MUSIC SOURCES
-------------

Local files
~~~~~~~~~~~

Add songs or entire folders to music. The mod scans subfolders and picks up
changes within a few seconds. New songs join the stations they match without
reshuffling the songs still to come.

- Formats: MP3, FLAC, WAV, OGG, MP4, M4A, AAC and WMA. Windows decodes the last
  four. Windows N editions may need the Media Feature Pack.
- Song names: The wheel uses the title and artist tags when available.
  Otherwise it shows the filename.
- Folders for stations: sort songs into folders (music\Rock, music\Jazz\Vinyl)
  and use folder = in a station file.
- Music kept elsewhere: put a Windows shortcut to that folder in music. Its
  songs play without being copied.
- Remove a song: Open Sources > Local Files, select a song, choose Remove song
  and confirm. The mod moves it to removed-music in your radio folder. To undo,
  move it back into music.

Jellyfin
~~~~~~~~

In the game, open Settings > Sources and find the Jellyfin section. Fill in
Server with the address and port you open Jellyfin at in a browser, for example
http://192.168.1.20:8096, then your Username and Password. Leave Password empty
for a user without a password. Then restart the game: Jellyfin connects when the
game starts.

Every station takes songs from Jellyfin as well as from the music folder, unless
its file says jellyfin = 0. A station's filters work the same on both. The
Jellyfin switch in Sources shows the connection's status, or what went wrong.
The mod asks Jellyfin only for what your stations need.

The settings are kept in jellyfin.ini in your radio folder, and you can edit
that file instead (the key names are in brackets below). The menu leaves your
other lines in it as they are.

- Jellyfin (enabled=1): off keeps your login and choices for later.
- Jellyfin libraries (library_source=): which of your Jellyfin libraries to take
  music from, by name as Jellyfin shows them, separated by ;, for example
  library_source=Music; Vinyl Rips. Empty (or *) takes every music library. A
  library you name is read whatever its type. A station can narrow this further
  with its own library_source=.
- Advanced > Jellyfin > Max bitrate (max_bitrate=) has the server convert songs
  above this many kbit/s to MP3 (32 to 320). 0 (the default) plays them as they
  are.
- Advanced > Jellyfin > Cache size (cache_mb=) limits the song cache in
  cache\jellyfin (default 2048 MiB).
- Advanced > Jellyfin > API key (api_key=) logs in with an API key (Dashboard >
  API Keys) instead of the password. Username still picks whose music and
  playlists play.

The keys library=, shuffle= and playlist= from version 1.9.5 are ignored now:
station files decide what plays.

The mod sends the password only to log in, once per game start, and doesn't
write your login to radio.log. The menu shows the password and API key as
stars. The password is readable in jellyfin.ini: keep that file private.
Outside your home network, use an https:// address. Windows must trust the
server's certificate.

If it doesn't play, check the status under the Jellyfin switch in Sources, or
search radio.log for "jellyfin:". If the server is off, the mod tries again
every 30 seconds. After a wrong username or password it stops until you
restart: Jellyfin locks an account after a few wrong passwords.

Formats the mod can't play, such as Opus, are converted to MP3 by the server. The
user needs "Allow audio playback that requires transcoding" in Jellyfin's user
settings for that.

LYRICS
------

Turn on Appearance > Show lyrics in Custom Radio Settings. The current synced
line of the song playing on your station shows at the bottom of the screen (one
line). Lyrics come from LRCLIB (https://lrclib.net) and
are cached in the lyrics folder beside radio.ini: the first play of a song needs
internet, and a song without synced lyrics shows nothing. The line
is drawn in its own click-through window, so it stays out of the game's own
recordings and screenshots.

More options are in radio.ini (restart after editing):

lyrics_x, lyrics_y       horizontal position and top edge, fractions of the window (0.5 = centre)
lyrics_size              text height, fraction of the window height
lyrics_color, lyrics_bg  RRGGBB or RRGGBBAA; an alpha of 00 in lyrics_bg draws no bar
lyrics_shadow            1 = drop shadow
lyrics_italic, lyrics_weight  slant and thickness (100-900)
lyrics_note              show the music note before the line
lyrics_track             show "Title|Artist: " before the line; cut with lyrics_title_chars and lyrics_artist_chars
lyrics_font              font face name; empty uses Segoe UI for Latin text and Microsoft YaHei UI for other scripts
lyrics_offset_ms         negative shows the lyrics sooner, positive later
lyrics_max_chars         cut longer lines (0 = no limit)

CONTROLS
--------

These are the defaults for a fresh install (controls_preset=custom). Updates
keep your existing bindings.
The wheel shows your assigned shortcuts. A dash means unassigned. The Custom
on/off shortcut and controller shortcuts for when the wheel is closed start
unassigned.

Action                 Keyboard    Xbox             PlayStation
---------------------  ----------  ---------------  -----------------
Next / previous song   End / Home  D-pad Up / Down  D-pad Up / Down
Play / pause           Pause       -                -
Rewind / fast-forward  U / O       LT / RT          L2 / R2
Volume down / up       - / =       B / Y            Circle / Triangle
Next station           Page Down   X                Square
Previous station       Page Up     -                -

Keyboard: Only seeking requires the wheel or a supported speaker screen. Song
shortcuts work when one of your stations plays nearby. Volume keys always adjust
your stations. The station shortcuts switch stations only with mode=hotkey or
mode=radio_off; with your stations on the wheel, pick them there.

Controller: Use the listed buttons with the wheel or speaker screen open. Volume
buttons adjust your stations or the built-in stations separately, five points per press
by default. For optional shortcuts with the wheel closed, see Advanced >
Controller - Anytime.

DualSense, DualSense Edge and DualShock 4 work directly without DSX or DS4Windows.
If your controller appears as an Xbox device, choose PlayStation under Appearance
> Controller icons. This only changes the prompts.

Previous song: This restarts the current song once you're more than three
seconds in. Press again near the beginning to go back a song.

Seeking: With your station playing, release the accelerator or brake before using the
triggers. A light press or a keyboard step moves one second. A full press moves
five seconds by default. Adjust Seek step under Controls > Controller - Radio
wheel. Hold to repeat.

Rebinding: Select the action under Controls or Advanced > Controller - Anytime.
Choose Change key or Change button, release the controls, then press your new key
or button combination. Review it and choose Save. Don't include the button that
opens the wheel in a wheel binding.

Controls presets
~~~~~~~~~~~~~~~~

Choose Controls preset at the top of Settings > Controls (or set
controls_preset in radio.ini) to replace every shortcut with one clean layout,
then restart the game. The menu reminds you when you save.

custom
  The default. Your own bindings from the menu or the key_ and pad_ lines.
auto
  The keyboard keys and the controller buttons below, all at once. The controls
  box shows the device you used last and switches as soon as you change device.
xbox / dualsense
  Controller buttons only, with Xbox or PlayStation names.
keyboard
  Keyboard keys only. The controls box and seek bar show no controller buttons.

The controller layout suits the game's hold D-pad Left radio wheel. Everything
sits under your right thumb, leaving the D-pad, bumpers (stations) and A / Cross
(radio on and off) to the game.

Action (wheel open)    Xbox               PlayStation           Keyboard
---------------------  -----------------  --------------------  -----------
Next / previous song   Tap Menu / View    Tap Options / Create  = / -
Next / previous station Hold Menu / View  Hold Options / Create . / ,
                       for 4 s            for 4 s
Play / pause           Hold RS for 2 s    Hold R3 for 2 s       P
Repeat song            Hold X for 2 s     Hold Square for 2 s   [
Volume up / down       Y / B              Triangle / Circle     0 / 9
Fast-forward / rewind  RT / LT            R2 / L2               O / U

The keyboard keys work without opening the wheel and fit any keyboard,
including 60% ones without Pause, Home, End or Page keys. Repeat is on [,
right next to P. Repeat has its own button on controllers, so it never shares
R3 with play / pause.

A tap changes the song when you let go, so holding never also skips. Change the
hold times under Controls > Controller - Radio wheel; the controls box shows
them, for example Next station (hold 4s). Holds work in a car and on foot,
with headphones or at a speaker. While a preset is set, the menu shows its
bindings greyed out; choose Custom to change them. Shuffle and Custom on/off
stay editable under every preset.

IN-GAME SETTINGS
----------------

Open Pause > Custom Radio Settings, directly below Settings. There's no separate
gameplay shortcut. Highlight a setting to see its default and when changes take
effect.

Match the other stations' volume
  In Playback, start with Custom at 90% and built-in stations at 100%. With game
  audio, these are roughly equal. It varies by song. The two levels save
  separately.

Play songs in order
  Turn off Playback > Shuffle, or put shuffle = 0 in one station's file. The
  shuffle shortcut only changes the current session.

Repeat a song
  Hold R3 on the radio wheel for 2 seconds while the song plays (X on Xbox,
  Square on PlayStation or [ on keyboard with a controls preset); hold again to
  stop. Playback > Repeat times sets how many more times it plays (0 = until you
  stop it).

Play music kept in another folder
  Put a Windows shortcut to that folder in the music folder. Its songs play
  without being copied.

Resume where I left off when tuning back in
  Turn off Playback > Radio Clock. By default, a station keeps moving while
  you're tuned away or out of range. Pausing stops the clock.

Even out quiet and loud songs
  Playback > Even out song volume is on by default. The mod uses ReplayGain tags
  or measures the track. Adjust the target under Advanced > Audio. Changes start with
  the next song.

Hear your station in other cars
  With game audio on, set World > Genre filter to Any taste, then adjust Custom
  Radio chance. At 10%, about one in ten eligible station choices is your first
  station (the one with the lowest order). Fixed
  stations and radios already playing don't change. Choose Off to stop new picks.

Rename a station
  In Sources > Stations, select the station and change Name, then restart the
  game. Or change name = in its file.

Sliders and switches save automatically. Choose Save for text, exact numbers and
bindings. Restore default resets one setting. Restore all resets only the current
tab. Both act immediately and leave your music, stations and Jellyfin login
alone.

Restart after editing radio.ini directly. See HELP AND LINKS below for the
settings reference.

Default logo
~~~~~~~~~~~~

Stations without their own logo show the default one. The CUSTOM artwork is
built in. Put a square logo.png (ideally 256 x 256) beside
radio.ini and restart to use your own. To restore the artwork, move your image
out, keep custom_logo=logo.png and station_icon=-1, then restart. Leave
custom_logo= empty to use the game's icon instead.

Fonts and button icons
~~~~~~~~~~~~~~~~~~~~~~

Open radio-menu-theme in the radio folder. Replace body.ttf or heading.ttf, or
swap individual PNGs in prompts using the same filenames. Restart the game. The
installer fills in missing files without replacing your overrides. The fonts
aren't installed in Windows. If the theme doesn't load, the mod has fallback fonts
and button graphics.

INSTALL OR UPDATE
-----------------

Close the game. On the first screen, choose [1] Install / Update. Select the
folder containing your runner executable, paste the path or press B to browse. You
can also drag the folder or executable onto the installer. For Larp, the parent
folder works too.

- ZIP (this edition): Installs the radio version you extracted. Keep the
  installer beside plugins and SOURCE.txt.
- Installer on its own: Downloads the latest release of the original mod, not
  this edition. Don't use it for the Stations edition.

Neither updates the radio in the background. Updates keep your settings,
bindings, music, stations, station logos and logo.png. Coming from the original
mod? Your radio.ini, jellyfin.ini and music stay; settings for the removed
services are no longer used, and an old youtube.txt, plex.txt or subsonic.ini
is left alone. To go back, install the original mod over this one.

Which VISE option should I pick?
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

VISE loads the mod. On standalone runners, the second prompt lets you choose:

1 - VISE and Custom Radio
  Checks for the latest VISE release and installs or updates it if needed, then
  installs the radio. If you already turned off the overlay, setup asks before
  enabling it.

2 - Custom Radio only
  Installs the radio without changing VISE, its settings or input plugins. Choose
  this to keep a working version.

0 - Cancel
  Stops before changing files.

After 1, setup asks whether to also install Kerosene, the mod menu. The answer
is no unless you type y. Say yes to use Kerosene and Custom Radio together:
VISE installs Kerosene and runs it itself, so you start the game the usual way
and both load. Kerosene opens with F4 and VISE Menu with Insert.

Already installed Kerosene with its own installer? It replaces VISE's loader
(xinput1_4.dll) with ViceHook's, so VISE and Custom Radio stop loading. Run
this installer again: it notices, offers to put VISE's loader back (Kerosene's
installer keeps it in Kerosene-backup), and can install Kerosene through VISE
instead.

Enter chooses 2 if the installer finds any signs of VISE, even an incomplete
installation. Otherwise it chooses 1. If you see No complete VISE install
detected, choose 1 to install VISE unless your runner provides its own compatible
loader.

Custom Radio has been tested with VISE 0.4.0, 0.5.0, 0.5.2, 0.6.2, 0.7.1, 0.8.0,
0.9.0 and 0.9.1. The newest, 0.9.1, is recommended. Update Custom Radio before
VISE, or both together: Custom Radio 1.9.2 and older can't open their settings on
VISE 0.9. If one of these is already working, choose 2 to update just the radio. Other versions may work. If setup
reports an incompatible interface, the radio won't load with that version.

Command-line installs
~~~~~~~~~~~~~~~~~~~~~

Replace C:\Games\Larp with your runner folder. The first command requests both
components without prompting. The second leaves VISE alone.

  Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp"
  Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp" /skipvise
  Install-GTA6-Custom-Radio.cmd /install "C:\Games\Larp" /kerosene

The third also installs Kerosene through VISE.

Runner compatibility
~~~~~~~~~~~~~~~~~~~~

Windows is the tested platform. The installer recognizes larp.exe (including
CNF-Larp), larpslop.exe, vodka.exe, vesper.exe, victory.exe, foxhound.exe,
darner.exe, oceandrive.exe and SHADDER (engine-v4\shadder-v4-engine.exe; pick
the SHADDER folder or engine-v4). Detection doesn't guarantee every build works.
On Nerr, check for an existing input loader before agreeing to replace it.

Frontier
~~~~~~~~

Turn off Custom Radio in the launcher but leave the integrated host on. Select the
runner folder, not script-host. The installer uses the built-in host. If its
folders are missing, repair Frontier first. Don't install a second VISE. Uninstall
the external radio before re-enabling the built-in one.

Where your files live
~~~~~~~~~~~~~~~~~~~~~

Standalone:
  <runner EXE folder>\plugins\gta6-custom-radio\
Frontier:
  <runner>\bin\script-host\gta6-custom-radio\

Larp usually keeps its executable in bin. If vodka.exe is in the main folder, look
for plugins right there.

Back up music, removed-music, stations, dj, radio.ini, jellyfin.ini, dj.ini,
logo.png and any custom theme files before moving installations.

Free up space or reset saved playback
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Close the game first.

- cache\jellyfin holds Jellyfin songs that already played. The mod downloads
  them again when needed.
- cache\dj holds the DJ's last few clips. The mod makes new ones as it goes.
- cache\tags.txt remembers the tags of your local songs. Deleting it makes the
  mod read them again.
- Folders left by the original mod (cache\plex, cache\subsonic and tools) aren't
  used by this edition: you can delete them.
- loudness.txt stores measurements. Deleting it makes the mod measure songs again.
- state.ini remembers the last station. Remove it only to forget that choice.

Uninstall
~~~~~~~~~

Close the game and choose [2] Uninstall on the first installer screen. Answer No
to "Delete that folder too?" to keep your songs, settings, stations and
recoverable tracks. VISE stays installed. Frontier keeps its shared profile.

Manual install, update and removal on standalone runners
~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

Install VISE first (https://github.com/letilav0/VISE/releases/latest). For a new
installation, copy the extracted plugins folder next to the runner EXE. Remove any
old gta6-fm.asi before starting. The new radio won't load alongside it.

To update, replace gta6-custom-radio.asi in plugins and both custom-index.lsix and
dj-index.lsix in the radio folder. Copy fonts and radio-menu-theme without
overwriting personal files. Keep your own radio.ini, jellyfin.ini and stations
folder.

To remove the mod by hand, delete only plugins\gta6-custom-radio.asi.

FAQ
---

Can I add music while playing? Yes. Add files to music: they join their
stations within a few seconds. New or changed station files, station logos and
Jellyfin settings need a restart.

How many stations can I have? 12 on the wheel. You can keep more files and
switch them with enabled =.

Can a song be on two stations? Yes, it plays on every station it matches.

Can I use my own logo? Yes. Give each station a picture with the same name as
its file, or put logo.png next to radio.ini for all of them.

Where did YouTube, Spotify, Plex and Subsonic go? This edition plays local
music and Jellyfin only. Install the original mod for those.

Will an update delete my music or settings? No. Use Install / Update, not
Uninstall.

Can I keep my VISE version? Yes. Choose Custom Radio only at the second prompt.
You still need a compatible loader.

TROUBLESHOOTING
---------------

No radio.log
  Check the radio folder for the runner you actually launched. On standalone
  setups, gta6-custom-radio.asi goes in plugins, beside the radio folder. Check
  vise.log for loading errors.

abi_mismatch in vise.log
  Using Custom Radio 1.7.0 with VISE 0.4.0? Update the radio to 1.7.1 or newer.
  Otherwise check the VISE version your runner loaded.

No settings row
  On VISE 0.5.0, update Custom Radio to 1.7.3 or newer and let your save finish
  loading. If the row is still missing, pause and look for Custom Radio Settings
  at the lower left. Click it or press F7: it opens with the keyboard in it
  (arrows to move, Left / Right to change, Enter to select, Tab between parts,
  F7 or Esc to go back). Try borderless mode if you can't see it.

Custom Radio Settings opens the normal Settings, or nothing
  Custom Radio 1.9.2 or older with VISE 0.9. Update Custom Radio.

HUD text is small or in a plain font
  Custom Radio 1.9.2 or older with VISE 0.5 or newer. Update Custom Radio.

Your stations aren't on the wheel
  Get out of the car and back in. Check wheel: and custom-radio: lines in
  radio.log and look for an old gta6-fm.asi. Is the file in stations, ending in
  .ini, with enabled = 1? Did you restart the game?

Only some stations are on the wheel
  12 at most: radio.log names the ones left out. Lower order puts a station
  first.

A station is silent
  Search radio.log for its name: it shows how many songs it found and any line
  it didn't understand. Check its filters, and that its songs have the tags you
  filter on.

A station has the wrong logo, or none
  Is the picture in stations, named like the file (or as icon = says)? A picture
  saved without an extension is found too. radio.log says which picture each
  station shows ("has no icon" means it found none), and its "logo:" lines say
  whether VISE took it. Stations that show the Thrillbilly logo (the game station
  they are copied from) instead of the CUSTOM one mean logos aren't reaching the
  wheel at all: the "logo:" lines say why, and vise.log (beside vise_core.dll)
  has VISE's side on its "game ui: picture asset override" line.

No sound
  Check the station, the radio volume and the game's Media volume. For a
  speaker, also check its own volume.

No local songs
  Put a supported song in the active profile's music folder. Wait a few seconds
  and refresh Sources > Local Files.

Two songs playing at once
  With game audio, check both .lsix files match game version 1.0.2.1. With the
  mod's own player, check silence_clone=1. A brief note at the start is a known
  limitation.

Black screen while loading
  Close the game, try custom_text=0 in radio.ini and restart. This disables custom
  station text.

Jellyfin songs don't play
  See the status under Sources > Jellyfin and jellyfin: lines in radio.log.
  Check library_source names against your Jellyfin libraries.

Missing progress bar or legend
  In Appearance, check Show progress bar and Show radio controls. Check
  enable_overlay in vise.ini. With enable_overlay=true, the mod can draw through
  VISE. If it uses a separate window instead, try borderless or windowed mode.
  Game-only recordings may miss that window. Check radio HUD: in the log.

Wrong buttons or missing icons
  Check your bindings, controls_preset in radio.ini and Appearance > Controller
  icons. Use the full installer to restore missing theme files.

Can't rebind in the menu
  A controls preset owns every binding. Set Controls > Controls preset to
  Custom and restart.

New settings are missing from radio.ini, or no stations folder
  The mod adds them when it starts. If they're still missing, the installer ran
  on its own and fetched the original mod instead of the build you extracted.
  Run it from the extracted folder, beside plugins and SOURCE.txt.

Inputs happen twice
  If Larp or Vodka already handles keyboard input, close the game, rename
  plugins\vise-mnk.asi to vise-mnk.asi.off and restart. Rename it back to undo.

Reporting a problem
~~~~~~~~~~~~~~~~~~~

Save the logs before restarting. In the radio folder, radio.log covers the current
run and radio.log.1 keeps the previous non-empty log. Another restart can replace
it. If there's no radio log, send vise.log from beside your standalone runner
executable.

This edition is a fork, so please don't report its problems to the original
mod's authors. When you describe a problem, include your runner, VISE and radio
versions, the station file, steps and symptoms. For missing or overlapping UI,
include a screenshot and HUD size. Remove private details. Never post
jellyfin.ini or tokens.

KNOWN LIMITATIONS
-----------------

- The radio indexes target GTA VI 1.0.2.1. Other game revisions may not work.
- Several stations on the wheel are new in this edition and haven't been tested
  in the game yet. If the wheel misbehaves, radio.log has wheel: lines saying
  what happened; try fewer stations (enabled = 0).
- Other drivers, shops and clubs only pick your first station.
- Linux and Proton support is incomplete. Switching apps can behave differently.
- Some players report brief cuts or crackling. We're investigating.
- You may hear a moment of the original song before your station takes over.
  Nearby Back Country radios can lose DJ lines or swap audio with your stations
  when both play the same recording.
- Linked music folders support playback but not in-game removal.
- Some runners need the alternate settings panel instead of the native pause menu.
- Controller wheel controls need D-pad Left held down. The game's single-press
  radio wheel option isn't supported for them yet.

CREDITS
-------

This mod is a PC/VISE port of GTA6-FM by mastersword64, originally a PS5 mod:
https://github.com/mastersword64/GTA6-FM

It's built on his work: the idea, the radio-wheel approach and the music player
design all come from GTA6-FM. The audio decoders (dr_mp3, dr_flac, dr_wav by David
Reid, stb_vorbis by Sean Barrett) come with his project. It runs on VISE by
letilav0:
https://github.com/letilav0/VISE

This edition
~~~~~~~~~~~~

The Stations edition (several stations on the wheel, station files, station
logos, Jellyfin library_source) was written for this fork. slopcast by
isidrosantiago (https://github.com/isidrosantiago/slopcast) helped with ideas:
its notes on how the game's radio wheel keeps its stations, names and logos
showed what to look for. No slopcast code is in this mod.

Contributors
~~~~~~~~~~~~

mastersword64
  GTA6-FM: the original PS5 mod this is built on
letilav0
  VISE: the script extender and SDK the mod runs on
kunaiss
  GTA6 Custom Radio: the PC/VISE port
gcardoso93
  Song title and artist on the radio wheel, the fix for a crash after loading a
  save, and YouTube songs that aren't downloaded yet playing again (HTTP 403),
  with a faster start and scrubbing
Switchbladd
  Settings: The native Custom Radio Settings menu, control remapping, custom
  station logos and the settings guide.
  Controls and HUD: Direct PlayStation support, skipping and seeking on the radio
  wheel and speakers, the controls legend, updated Now Playing panel and progress
  bar, HUD positioning, button icons and Cyrillic fonts.
  Music library: Managing local files and YouTube links in-game, adding music or
  removing the current song during playback, Radio Clock, remembering the selected
  playlist and preserving queue order.
  Audio: Routing music (including Spotify) through the game, world radios and
  speakers (world_genre), WMA support, the music_boost limiter, the volume curve,
  saved volume levels and fixes for the Spotify mixer and web player.
  Compatibility: VISE 0.4.0 and 0.5.0 support, optional VISE updates in the installer,
  upgrade safeguards and automated compatibility tests.
JaredWogan
  In-game audio on runners that decode sound on their own threads, such as vodka
Mbappinho
  The fix for a crash when a media player hands back an empty session

HELP AND LINKS
--------------
https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/tree/multi-station
https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/blob/multi-station/SETTINGS.md
https://github.com/Sleepsong/GTA-6-Custom-Radio-Station/blob/multi-station/docs/pause-row.md

See SOURCE.txt for the matching source. See LICENSE-NativeUI.txt and
LICENSE-MinHook.txt for the included components.
