# Frame Perfect Assist (Geode mod)

Targets **Geode v6.1.0** and **Geometry Dash 2.2091** (Windows).

## Easiest way to build: GitHub, no tools needed

1. Make a free GitHub account and create a new **empty** repository.
2. Click **"uploading an existing file"** and drag in everything from this folder,
   including the hidden `.github` folder. (If your file browser hides it, turn on
   "show hidden files", or create the file `.github/workflows/build.yml` on GitHub
   and paste in its contents.)
3. Commit. Open the **Actions** tab and wait about 5 minutes for the build to finish.
4. Open the finished run and download **Build Output**. Unzip it to get
   `local.frame-perfect-assist.geode`.
5. Put that file in:
   `D:\SteamLibrary\steamapps\common\Geometry Dash\geode\mods`
6. Start GD and go to **Geode -> Frame Perfect Assist -> Settings** to change the
   **Intensity** slider and the toggles.

## Building on your own PC

Install the Geode CLI and SDK (see docs.geode-sdk.org, "Getting Started"), plus
Visual Studio 2022 with C++ and CMake. Then, from this folder:

```
geode build
```

## Settings

| Setting | What it does |
|---|---|
| Enabled | Master on/off switch |
| Intensity (0-10) | How many frames (at 60 FPS, about 17 ms each) of error are forgiven |
| Forgive early clicks | Holds an early click and fires it when you reach the orb or land |
| Forgive late orb clicks | Activates the orb you just passed if you click a moment late |
| Forgive late jumps off edges | Coyote time for cube, ball, robot and spider |

Start around **2-3**. Above 5 it starts to feel like the game is playing for you.

## If the build fails

The game's internal names change between GD updates. If GitHub Actions shows an
error such as `no member named 'm_touchingRings'`, copy the error text and send it
to Claude to fix.
