# AsciiScreensaver360

A 24-bit truecolor ASCII & Pixel Art screensaver suite for Xbox 360 featuring **46 anti-burn-in visual modes**, **4 render pipelines** (`ASCII Text`, `Pixel Art Solid`, `Pixel Art CRT/LED`, `Hybrid`), **22 color themes**, **8 character sets**, and live controller customization.

## Highlights
- **Anti-Burn-In Design:** Setting/rising sun cycle with starry night transition, drifting & phasing moons, relocating twinkling stars, 360° seamless panning landscapes, and a slow-panning Gold Concept Hypercar.
- **46 Visual Modes:** Color Rain (Glass Matrix), Matrix Digital Rain, Confetti Bursts, Starfield Warp, Neon Skyline & Phasing Moon, Aurora Borealis Pine Forest, Ocean Sunset (Setting Sun Cycle), Ocean Sunset (Classic Waves), Generative Plasma Art, Digital & Analog Clocks, Playable AI Pong (Left Stick), Space Shooter Demo, Auto-Runner Platformer, Fireworks Show, 3D Spinning Donut, ASCII Fireplace, Bouncing Xbox 360 Logo, 3D Vortex Tunnel, 360° Panning Landscapes, Gold Concept Hypercar, Desert Canyon, Playable OutRun 3D Racing Sim (Left Stick), Cosmic Nebula, Spiral Galaxy, 3D Wormhole, Stargate SG-1 (Milky Way), Stargate Atlantis (Pegasus), Legend of Zelda (Triforce), Conway's Game of Life, Mandelbrot Fractal Zoom, Chladni Figures (Shifting Sands), Tropical Aquarium, Prank Error/Update Screens, Soap Bubbles, Underwater Bubbles, Rolling Marbles, Lava Lamp, Shifting Rainbows, Snowflake Generator, Deep Space Voyage, Retro News Reel, Nyan Cat, and Auto-Cycle Slideshow.
- **Live Controls While Running:**
  - `LB / RB`: Switch Style
  - `R3`: Cycle Render Mode (`ASCII` / `Pixel Solid` / `Pixel CRT/LED` / `Hybrid`)
  - `Y`: Color Theme | `X`: Speed | `L3`: Character Set
  - `D-Pad Left/Right`: Density | `D-Pad Up/Down`: Trail Fade | `LT / RT`: Font Size
  - `Left Stick`: Play AI Pong or steer OutRun 3D Racing Sim
  - `A`: Save Settings | `B / Start`: Return to Menu

## Building
Requires Xbox 360 XDK (`XEDK`) and Python 3:
```powershell
python build.py
```
Outputs `Release\AsciiScreensaver360.xex`.
