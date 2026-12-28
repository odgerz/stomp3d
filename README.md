# STOMP3D

**Bare-metal native Linux flat-shaded 3D mech combat simulator in pure C11 + SDL2 + OpenGL 2.1.**

No engine, no external assets, no runtime bloat: just flat-shaded triangles, a minimalist 1995-style vector cockpit HUD, and a Hori Fighting Stick Mini if you have one on the desk.

## Features

- **Flat-shaded OpenGL 2.1 renderer** with solid, slope-lit terrain, distance fog, and a starfield sky.
- **1995-style minimalist vector HUD** framed by thick angular cockpit struts with a chin-glass viewport below: circular amber radar, green compass tape, weapon list, lock box, target-damage MFD, `HEAT` / `DH/DT` / `JETS` gauges, and a wireframe armor paper doll.
- **Three cameras:** Cockpit, HUD-Only, and 3rd-person Chase (`V` or `F1`-`F3`), plus pure vector wireframe mode (`F4` or `--wireframe`).
- **4 starting chassis:** `KESTREL-35`, `ORBITAL-50`, `ANVIL-75`, `MONOLITH-100`.
- **Wave Survival unlockables**, saved to `~/.config/stomp3d/unlocks.cfg`: clear wave 2 for Stealth Black paint (`P`), wave 3 for `MANTIS-60`, wave 5 for `SIEGE-110`, and wave 7 for `ONYX-35`.
- **7 original weapons:** `PLASMA-C`, `BEAM-M`, `BEAM-L`, `AUTOCAN-5`, `RAIL-20`, `SEEKER-15`, `SALVO-6`.
- **4 biomes:** Dusk Tundra, Martian Red, Canyon Amber, Night Ops.
- **8-zone armor and internal damage** with inward transfer when a zone is destroyed.
- **Game modes:** Duel, Wave Survival, Lance Skirmish, LAN Duel, Mission Mode, Mirrored-City CTF, and Demo.
- **Native SDL2 Hori Fighting Stick Mini support** (hot-plug safe, hat + axes + buttons).
- **TCP LAN 1v1** with `--host` / `--join`, plus a plain-text `--2p-bridge` for bot players.
- **Demo / attract mode** (`--demo`) that never grabs the mouse, and `F8` to toggle mouse grab anytime during play.
- **221-assertion `--self-test`** for headless verification.

## Mission Mode

Pick **MISSION MODE** from the main menu, or start with `--mode mission` / `--mission <id>`.

The campaign is a plain-text file, `missions.txt`, loaded from `--missions <path>`, then `./missions.txt`, then `$XDG_CONFIG_HOME/stomp3d/missions.txt` (or `~/.config/stomp3d/missions.txt`). If none exists, a built-in 5-mission campaign is used, so the binary always runs standalone. The file uses simple `[mission]` blocks with `#` comments, and the shipped `missions.txt` starts with a documented copy-paste template.

Supported keys: `id`, `title`, `sector`, `sky` (`DUSK`, `NIGHT`, `DESERT`, `ARCTIC`, `ASH`), `objective` (`ELIMINATE`, `SURVIVE` with `time_limit`, `BOSS` with `boss`), `credits`, `briefing` / `briefing2` / `briefing3`, `debrief` / `debrief2`, and 1-8 `enemy = CHASSIS, COUNT` or `enemy = WAVE, CHASSIS, COUNT` lines. Bad lines and unknown chassis names are skipped.

Each mission shows a briefing before the drop and a debrief with credits earned afterward. `ENTER` on the debrief chains to the next mission. Pilot credits and completed mission IDs are saved in `~/.config/stomp3d/unlocks.cfg` next to the wave unlocks. On the mission select screen, `LEFT`/`RIGHT` picks a Hangar Shop item and `U` buys it: Stealth Black paint (800 CR), `MANTIS-60` (1500 CR), `SIEGE-110` (3000 CR), `ONYX-35` (4500 CR).

## Mirrored-City CTF

Pick **CTF MODE** from the main menu, or start with `--ctf`. Add `--host`, `--join`, or `--2p-bridge` for 2P LAN CTF.

The city is a point-symmetric layout of 14 flat-shaded blocks around Blue base (north-west) and Red base (south-east). Buildings block mech movement (with wall sliding) and stop lasers, cannons, and missiles.

- Walk over the enemy flag to take it. The HUD shows `CARRYING ENEMY FLAG`.
- Carry it back to your own base while your flag is home to capture. First to 3 captures wins (`--ctf-caps <n>`).
- Destroying a carrier drops the flag. Touching your own dropped flag returns it; dropped flags also return after 15 seconds. Touching the enemy's dropped flag picks it up.
- Destroyed mechs respawn at their base after 4 seconds.
- 1P matches are 2v2 against AI that navigate around buildings, grab flags, chase carriers, recover dropped flags, and escort.
- The HUD shows `BLUE n [HOME|TAKEN|DROP]` and `[HOME|TAKEN|DROP] n RED`.

## Screenshots

![Title screen](screenshots/title.png)

*Title screen: mode select, chassis and biome picker.*

![Cockpit view](screenshots/cockpit.png)

*Cockpit view on Dusk Tundra with the vector HUD and cockpit struts.*

![Chase camera](screenshots/chase.png)

*3rd-person Chase camera during a lance skirmish.*

![Mission Mode](screenshots/mission.png)

*Mission Mode: ASHFALL drop under the ash sky, chase camera, mission HUD.*

![Mirrored-City CTF](screenshots/ctf.png)

*Mirrored-City CTF: flat-shaded buildings, flag stand, and the centered CTF score HUD.*

## Build

Dependencies (Debian / Ubuntu):

```bash
sudo apt install build-essential libsdl2-dev libgl-dev
```

From git:

```bash
git clone https://github.com/odgerz/stomp3d.git && cd stomp3d && make && ./stomp3d
```

From the release tarball:

```bash
curl -L https://github.com/odgerz/stomp3d/releases/latest/download/stomp3d-src.tar.gz | tar -xz && cd stomp3d && make && ./stomp3d
```

Run the self-test with `make test` or `./stomp3d --self-test`.

## Controls

| Input | Action |
| --- | --- |
| `W` / `S` | Throttle up / down |
| `A` / `D` | Turn left / right |
| Mouse / `Q` / `E` | Twist torso |
| `1`-`4` / Left mouse | Fire weapon groups 1-4 |
| `Space` | Alpha strike |
| `Shift` | Jump jets |
| `T` / `Tab` | Cycle target |
| `O` | Thermal override |
| `P` | Pause (in combat) / toggle Stealth Black paint (title, once unlocked) |
| `B` / `F5` | Cycle biome |
| `V` / `F1`-`F3` | Cycle camera / Cockpit, HUD-Only, Chase |
| `F4` | Toggle wireframe |
| `F8` | Toggle mouse grab |
| `Esc` | Back / quit to menu |
| Hori Fighting Stick Mini | D-pad or stick: throttle and turn. Buttons 1-4: fire groups 1-4. Button 5: alpha strike. Button 6: jump jets. Button 7: cycle target. Button 8: thermal override. Select: cycle camera. Start: pause / confirm. |

## Command-line options

```
--host [addr:]port                 Host 1v1 LAN TCP duel
--join host:port                   Join 1v1 LAN TCP duel
--2p-bridge <unix_path|host:port>  2P plain-text (I/S) bot bridge
--demo                             Boot straight into Demo mode (ungrabbed mouse)
--mode <title|duel|wave|skirmish|mission|ctf|demo>
--missions <path>               Mission campaign file
--mission <id>                  Start Mission Mode at mission id
--ctf                           Mirrored-city Capture the Flag
--ctf-caps <n>                  CTF captures needed to win (default 3)
--biome <snow|martian|canyon|night>
--chassis <kestrel|orbital|anvil|monolith|mantis|siege|onyx>
--cam <cockpit|hud|chase>          Initial camera mode
--wireframe                        Pure retro vector wireframe mode
--mute                             Disable procedural SDL2 audio
--fullscreen                       Start in fullscreen
--width <W> --height <H>           Window size (default 1280x720)
--self-test                        Run headless C unit tests
--version                          Print version
--help                             Show this help
```

## License

MIT License. Copyright (c) 2026 odgerz. See [LICENSE](LICENSE).
