# Building Sonividens from source

Building from source is the path that always works — no SmartScreen prompts,
no Smart App Control blocks, no certificate trust required. The instructions
below assume you've never used a C++ toolchain before. It takes ~10 minutes
of mostly-waiting and one download.

## Windows (recommended)

### 1. Install the free build tools (one-time, ~5 minutes)

Download and run the **Visual Studio Build Tools** installer:

> <https://visualstudio.microsoft.com/visual-cpp-build-tools/>

In the installer, on the **Workloads** screen, check exactly one box:

- ✅ **Desktop development with C++**

That's it. The default sub-components (MSVC compiler, Windows SDK, CMake)
are what you want — don't change anything on the right-hand panel. Click
**Install**. Coffee break. The install is ~5 GB.

When it's done, you don't need to launch anything — the toolchain installs
silently and is available via the Developer PowerShell.

### 2. Download Sonividens's source

Either click **Code → Download ZIP** on
[the GitHub repo](https://github.com/bozcomlekci/Sonividens) and extract it, or
if you already have `git`:

```powershell
git clone https://github.com/bozcomlekci/Sonividens.git
cd Sonividens
```

### 3. Build

Open **Developer PowerShell for VS** from the Start menu (it's installed by
the Build Tools). Navigate to the Sonividens folder and run:

```powershell
cmake -S . -B build
cmake --build build --config Release
```

The first command takes ~10 seconds (configures the project). The second
takes ~30 seconds (compiles). When it finishes you'll have:

```
build\Release\sonividens.exe
```

### 4. Run

From the Sonividens folder (so the program can find `assets/shaders/`):

```powershell
.\build\Release\sonividens.exe
```

Or double-click the `.exe` in File Explorer — same effect.

That's it. No warnings, no permission prompts, because Windows treats
binaries you built yourself as trusted.

---

## What if I see a "rc.exe not found" error?

The resource compiler ships with the Windows SDK. If `cmake --build` says it
can't find `rc.exe`, you're running `cmake` from a regular PowerShell window
instead of the **Developer PowerShell for VS**. Close it, open the right one
from the Start menu, and retry.

## What if I see "MSBuild not found"?

Same fix — use **Developer PowerShell for VS**, not a regular terminal.

## Linux

The non-render modules build cleanly on Linux. The Win32 OpenGL render layer
in `src/render/` currently uses `WINAPI` in function-pointer typedefs and
won't compile as-is on Linux. Fixable with a small `#ifdef` cleanup; not yet
done. PRs welcome.
