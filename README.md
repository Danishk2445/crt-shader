<img width="491" height="519" alt="Screenshot_20260519_113215" src="https://github.com/user-attachments/assets/5f2b34a3-76c8-4c79-accb-eed4b5c6c21e" />


# crt-viewer

A small native C program that displays an image inside a window with a real
GLSL CRT shader applied on top: scanlines, barrel curvature, RGB aperture
mask, vignette, chromatic aberration, and subtle flicker.

## Dependencies

- A C compiler (`gcc` or `clang`)
- `make`
- `pkg-config`
- GLFW 3 (`glfw`)
- GLEW (`glew`)
- An OpenGL 3.3 capable driver

### Install on Arch / Manjaro

```sh
sudo pacman -S --needed base-devel pkgconf glfw glew
```

### Install on Debian / Ubuntu

```sh
sudo apt install build-essential pkg-config libglfw3-dev libglew-dev
```

### Install on Fedora

```sh
sudo dnf install gcc make pkgconf-pkg-config glfw-devel glew-devel
```

### macOS (Homebrew)

```sh
brew install glfw glew pkg-config
```

> The image loader (`stb_image.h`) is already vendored in this repo, so you do
> not need libpng / libjpeg / etc.

## Build

```sh
make
```

This produces a `./crt_viewer` binary. To rebuild from scratch:

```sh
make clean && make
```

## Run

```sh
./crt_viewer path/to/image.png
```

Supports PNG, JPEG, BMP, TGA, GIF (first frame), PSD, and HDR via
`stb_image`. The window opens at the image's resolution (scaled to fit your
monitor while preserving aspect ratio).

Controls:

- **Esc** — quit
- **Close button** — quit
- The window is resizable; the image is letterboxed to preserve aspect ratio.

## Tweaking the effect

All effect strengths are `const float` values at the top of `crt.frag`:

| Constant         | What it does                                  |
| ---------------- | --------------------------------------------- |
| `CURVATURE`      | Barrel distortion amount (x, y)               |
| `CHROMA_PX`      | Chromatic aberration offset in pixels         |
| `SCANLINE_MIN`   | Darkness of scanlines (lower = stronger)      |
| `MASK_DIM`       | Brightness of off-channels in the RGB mask    |
| `FLICKER_AMOUNT` | Brightness wobble amplitude (0 disables)      |
| `FLICKER_HZ`     | Flicker frequency in Hz                       |
| `VIGNETTE_INNER` | Radius where the vignette begins              |
| `VIGNETTE_OUTER` | Radius where the vignette is fully dark       |
| `OUTPUT_GAMMA`   | Final brightness curve (<1 brightens)         |

Shaders are loaded from disk at runtime (next to the executable), so you can
edit `crt.frag`, save, and just re-run `./crt_viewer` — no rebuild needed.

## File layout

```
crt_shader/
├── Makefile        # build rules (pkg-config glfw3 + glew)
├── main.c          # GLFW window, GL setup, texture upload, render loop
├── crt.vert        # passthrough vertex shader (fullscreen triangle)
├── crt.frag        # CRT fragment shader
├── stb_image.h     # vendored single-header image loader (public domain)
└── crt_viewer      # built binary (after `make`)
```

## Notes

- On Wayland sessions the program forces GLFW's X11 backend (via
  `glfwInitHint(GLFW_PLATFORM, GLFW_PLATFORM_X11)`), because GLEW initializes
  through GLX. XWayland handles this transparently — you do not need to log
  out of Wayland.
- Requires GLFW 3.4+ for the `GLFW_PLATFORM` hint. On older GLFW (3.3) the
  hint is compiled out and the program will use whatever backend GLFW picks.
