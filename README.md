# Zombie Shooter 3D

A third-person zombie shooter for Windows and Android, written in C++ with [raylib](https://www.raylib.com). You're a soldier holding a city street in daylight while zombies come at you in waves.

![A grenade going off on wave 5](grenade_blast.png)

Both versions are built from the same source file. The Windows one is mouse and keyboard, the Android one is touch.

## Download

Get the latest version from the [Releases page](../../releases/latest).

- **Windows:** download `ZombieShooter3D-Windows.zip`, unzip it and run `ZombieShooter3D.exe`. Keep the `data` and `data3d` folders next to it.
- **Android:** download `ZombieShooter3D.apk` and open it on your phone. You'll need to allow installs from outside the Play Store.

Windows may warn about an unknown publisher because the game isn't code-signed. Choose "More info", then "Run anyway".

## The game

- The waves keep getting bigger, and every third one brings a giant.
- Rifle, shotgun and grenades. Headshots are worth aiming for.
- Red drums explode. Wait until a few zombies are standing next to one.
- A zombie that goes down isn't always dead. Some keep crawling towards you.
- Bodies fall with physics, and explosions throw pieces around.
- A fighter jet passes over the street every 30 seconds.
- Your best score is saved.

![Crawling zombies on wave 3](crawling.png)

It's a gory game, so not one for kids.

## Tech stack

| Part | Used |
|---|---|
| Language | C++17, a little Java for Android |
| Library | raylib |
| Graphics | OpenGL 3.3 on Windows, OpenGL ES 3 on Android, custom GLSL shaders |
| Builds | Bash scripts, mingw-w64, Android NDK |
| Asset tools | Python and Blender |

## Controls

**Windows**

| Key | Action |
|---|---|
| A / D or arrow keys | Move |
| Mouse | Aim |
| Left click | Shoot |
| Right click or G | Grenade |
| R | Reload |
| Space | Roll |
| 1 / 2 or mouse wheel | Change weapon |
| Esc | Pause |
| F11 | Full screen |
| M | Sound on/off |

**Android**

Move with your left thumb and touch a zombie to aim and shoot. Reload, grenade, dodge and weapon change have their own buttons. Auto fire can be switched on or off in the menu.

The menu also has a portrait/landscape switch. In portrait the camera sits higher, and the soldier can walk up and down the street as well as sideways.

## Performance

About 100 FPS on a laptop-class Intel UHD GPU, and a steady 60 FPS on the Android phone used for testing. If a device can't keep up, the game lowers its render resolution on its own.

Android needs version 7.0 or newer and OpenGL ES 3.

## Building

The build scripts run on Linux or WSL.

**Windows** (needs `mingw-w64`; raylib is already in `lib/`):

```bash
bash windows/build3d.sh
```

This creates `windows/ZombieShooter3D.exe`. Keep it next to the `data` and `data3d` folders, because it loads everything from there.

**Android** (needs NDK r27c, the Android 15 SDK and build tools, JDK 17 and the raylib source):

```bash
export ANDROID_TOOLS=/path/to/android-tools
export RAYLIB_SRC=/path/to/raylib/src
bash android/build3d.sh
```

The app is signed with your own key. Put a password in `KEYSTORE_PASS` or in `android/signing.pass`, and the script makes a key on the first build.

The script expects a certain folder layout inside `ANDROID_TOOLS`. The paths are at the top of `android/build3d.sh` if yours is different.

## Project structure

```
zombie-shooter/
├── src/
│   ├── main3d.cpp            game code
│   └── render3d.h            renderer: shaders, shadows, animated models
├── windows/
│   ├── build3d.sh            Windows build
│   ├── data/                 sounds, fonts, muzzle flashes
│   ├── data3d/               models, textures, animations
│   └── CREDITS.txt           asset sources and licences
├── android/
│   ├── build3d.sh            Android build
│   ├── AndroidManifest3d.xml
│   ├── fit_window.c          lets the screen rotate while the game runs
│   ├── java/                 Android activity
│   ├── res3d/                app icon
│   └── data3d/               smaller textures for phones
├── lib/                      raylib headers and Windows library
└── tools/                    scripts that prepare models, textures and sounds
```

## Credits

Models, textures and most sounds come from other artists, including Microsoft Rocketbox, Poly Haven, Quaternius, Kenney, Grab3D and Unity Labs. The zombies are Rocketbox characters modified for this game.

- "Zombie" by [pixelhouse](https://opengameart.org/content/zombie), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/) (falling animation used)
- "F22 Raptor FREE" by [NLM](https://sketchfab.com/3d-models/f22-raptor-free-2a64abf0866a405c865466c7642ca689), [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/) (wheels and weapons removed, textures baked)
- "Gunshot Sounds" by [Tabasco / Vincent Sevedge](https://opengameart.org/content/gunshot-sounds), [CC BY 3.0](https://creativecommons.org/licenses/by/3.0/)

The full list with licences is in [windows/CREDITS.txt](windows/CREDITS.txt).

## Contact

Ali Naveed. Message me here on GitHub if you'd like something similar built.
