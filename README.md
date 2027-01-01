<div align="center">

<img src="lucidgrasp.png" alt="LucidGrasp logo" width="140" />

# LucidGrasp

### Find matching images on your computer — fast.

**LucidGrasp** helps you spot duplicate, edited, or look-alike images across a folder, a drive, or even a whole system.  
Pick a photo, choose where to look, and LucidGrasp shows the closest matches with a clear similarity score.

<br/>

[![Downloads](docs/badges/downloads.svg)](https://github.com/dialga-cmd/LucidGrasp/releases)
[![Latest release](docs/badges/release.svg)](https://github.com/dialga-cmd/LucidGrasp/releases/latest)
[![Build](docs/badges/build.svg)](https://github.com/dialga-cmd/LucidGrasp/actions)
[![License: MIT](docs/badges/license.svg)](LICENSE)
[![Platforms](docs/badges/platforms.svg)](#-download-lucidgrasp)
[![Stack](docs/badges/stack.svg)](#-how-it-finds-matches)

<br/>

[**Download**](#-download-lucidgrasp) · [**See it in action**](#-see-it-in-action) · [**Quick start**](#-quick-start) · [**How it works**](#-how-it-finds-matches) · [**Privacy**](#-privacy--safety)

</div>

---

## ✨ What is LucidGrasp?

Got a photo and don't know where the copy is?  
Got an edited version and want to find the original?  
Got a huge image folder and no time to scroll forever?

**LucidGrasp does the looking for you.**

It scans the images you point it to, compares them to the image you choose, and ranks the best matches. It can catch images that were:

- resized or saved again
- color-graded or filtered
- brightened, darkened, or contrast-adjusted
- saved as a similar-looking copy

> **Simple idea:** you bring the image. LucidGrasp finds the look-alikes.

---

## 📸 See it in action

<div align="center">
  <table>
    <tr>
      <td align="center" width="33%">
        <img src="screenshots/1.png" alt="LucidGrasp main window" width="100%" /><br/>
        <sub><b>Pick a library and a query image</b></sub>
      </td>
      <td align="center" width="33%">
        <img src="screenshots/2.png" alt="LucidGrasp search results" width="100%" /><br/>
        <sub><b>See the closest matches ranked clearly</b></sub>
      </td>
      <td align="center" width="33%">
        <img src="screenshots/3.png" alt="LucidGrasp preview and actions" width="100%" /><br/>
        <sub><b>Preview results and take action</b></sub>
      </td>
    </tr>
  </table>
</div>

---

## 🚀 Why people use it

<table>
  <tr>
    <td width="50%">🔎 <b>Find similar images fast</b><br/>Search a folder, a drive, or a whole filesystem.</td>
    <td width="50%">🎯 <b>See a clear match score</b><br/>Every result shows how close it looks to your query image.</td>
  </tr>
  <tr>
    <td width="50%">🎚️ <b>Control how strict it is</b><br/>Adjust the similarity threshold to show only strong matches.</td>
    <td width="50%">⚡ <b>Stays responsive</b><br/>Indexing and searching run in the background, and you can cancel anytime.</td>
  </tr>
  <tr>
    <td width="50%">🖥️ <b>Feels at home on your desktop</b><br/>Uses your system look and supports light/dark appearance.</td>
    <td width="50%">🔒 <b>Local-first by design</b><br/>Your library and local searches stay on your machine.</td>
  </tr>
</table>

---

## 🧭 Quick start

Getting your first result takes just a few clicks:

1. **Open LucidGrasp**
2. **Choose a Library** — the folder you want to scan
3. **Click “Index Library”** — LucidGrasp builds a searchable index
4. **Pick a Query Image** — the image you want to match
5. **Click “Search”** — review the results, sorted by similarity

```text
Choose folder  →  Index images  →  Pick image  →  See matches
```

> [!TIP]
> The first index may take a while for large folders. After that, LucidGrasp reuses the saved index so future searches are much quicker.

---

## 📦 Download LucidGrasp

Prebuilt releases are available for **Linux**, **Windows**, and **macOS**.

<div align="center">

| Platform | Best option | What to expect |
|:---:|:---|:---|
| 🐧 Linux | Installer script / package manager | Easy setup, with dependency help |
| 🪟 Windows | Setup installer | Bundled app, standard install/uninstall |
| 🍎 macOS | DMG | Drag to Applications and run |

</div>

### Option 1: One-line installer (recommended)

**Linux / macOS**

```bash
curl -fsSL https://github.com/dialga-cmd/LucidGrasp/releases/latest/download/install.sh | sh
```

**Windows (PowerShell)**

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -Command "irm https://github.com/dialga-cmd/LucidGrasp/releases/latest/download/install.ps1 | iex"
```

<details>
<summary><b>Want to review the installer first?</b></summary>

<br/>

```bash
curl -fsSL https://github.com/dialga-cmd/LucidGrasp/releases/latest/download/install.sh -o install.sh
less install.sh
sh install.sh
```

**Useful Linux/macOS options**

| Option | What it does |
|---|---|
| `--version VERSION` | Install a specific release |
| `--prefix DIR` | Install to a custom location (Linux) |
| `--system` | Install system-wide |
| `--appimage` | Install the AppImage (Linux) |
| `--no-deps` | Skip dependency installation |
| `--no-verify` | Skip checksum verification |
| `--uninstall` | Remove a previous install |
| `--dry-run` | Preview actions without changing anything |

**Windows options:** `-Version`, `-Destination`, `-NoDeps`, `-NoVerify`, `-Uninstall`, `-DryRun`

</details>

### Option 2: Package managers

| Channel | Install |
|---|---|
| Snap Store | `sudo snap install lucidgrasp` |
| Ubuntu PPA | `sudo add-apt-repository ppa:realdialga/lucidgrasp && sudo apt update && sudo apt install lucidgrasp` |
| Scoop (Windows) | `scoop bucket add lucidgrasp https://github.com/dialga-cmd/lucidgrasp-bucket && scoop install lucidgrasp` |
| OBS | Use the instructions on the [OBS package page](https://build.opensuse.org/package/show/home:dialga-cmd/lucidgrasp) |

### Option 3: Manual download

Download the latest file from the [**Releases page**](https://github.com/dialga-cmd/LucidGrasp/releases/latest).  
Each release asset includes a matching `.sha256` file for verification.

<details>
<summary><b>Manual install notes by platform</b></summary>

<br/>

#### Linux

```bash
sudo apt install qt6-base-dev libopencv-dev
tar -xzf lucidgrasp-linux-x64.tar.gz
cd LucidGrasp
./LucidGrasp
```

If your distro has an incompatible OpenCV build, use the Snap/PPA/OBS package or build from source.

#### macOS

1. Download `lucidgrasp-macos-<version>.dmg`
2. Open it and drag **LucidGrasp.app** to **Applications**
3. On Apple Silicon (current x86_64 build), install Rosetta 2 if needed:

```bash
softwareupdate --install-rosetta --agree-to-license
open /Applications/LucidGrasp.app
```

#### Windows

1. Download `LucidGrasp_Setup_x64.exe`
2. Run the installer
3. Launch LucidGrasp from the Start menu

To uninstall, use **Add or Remove Programs** in Windows Settings.

</details>

---

## 🧠 How it finds matches

You don't need to know the math to use LucidGrasp — but here's the simple version.

When you search, LucidGrasp looks at images in more than one way, then combines the results into one similarity score:

```mermaid
flowchart LR
    A[Your query image] --> B[Quick scan across indexed images]
    B --> C[Compare the best candidates closely]
    C --> D[Final similarity score]
```

### What it checks

| What LucidGrasp looks at | Why it helps | Weight |
|---|---|:---:|
| **Overall structure** | Catches the same image even if colors were edited | 45% |
| **Distinct visual details** | Catches matching shapes, corners, and textures | 35% |
| **Color distribution** | Catches images that share a similar color mix | 20% |

> [!NOTE]
> LucidGrasp is built to handle real-world edits like recolors, filters, contrast changes, and resized copies — not just exact duplicates.

<details>
<summary><b>A bit more detail (optional)</b></summary>

<br/>

- LucidGrasp compares images using a mix of structural similarity, feature matching, and color-histogram comparison.
- For large libraries, it first narrows the field with a fast in-memory pass, then runs the heavier comparison only on the top candidates.
- This keeps searches practical even when your library is big.

</details>

---

## 🌐 Surface Scan (bring your own key)

LucidGrasp also includes an early **Surface Scan** feature for checking where a selected image appears on the web.

- **Optional** — only runs when you start it
- **Bring your own key** — LucidGrasp does not ship shared API keys
- **You stay in control** — keys are stored in your OS keychain when available, or in a private local settings file

Open it from: **Internet → Surface Scan — API Keys…** and **Internet → Surface Search…**

> [!IMPORTANT]
> Surface Scan is still evolving. Some providers are already wired for reverse-image lookup, and provider support depends on the key/service you configure.

---

## 🛠️ Build from source

Want to build it yourself? Here’s the short version.

### Linux

**You’ll need:** CMake, Qt6, OpenCV, and a C++17 compiler.

```bash
sudo apt install cmake qt6-base-dev libopencv-dev g++
git clone https://github.com/dialga-cmd/LucidGrasp.git
cd LucidGrasp
mkdir build && cd build
cmake ..
make
./LucidGrasp
```

<details>
<summary><b>Windows / macOS build notes</b></summary>

<br/>

#### Windows

- Use **Qt 6.8 LTS** with the **MSVC 2022 64-bit** component.
- You’ll also need Visual Studio/MSVC Build Tools, CMake, and OpenCV binaries for Windows.
- After installing dependencies, configure with CMake and build the `LucidGrasp` target.

#### macOS

- Install Qt6 and OpenCV, then build with CMake.
- The project includes macOS bundle metadata (`Info.plist.in`) and an icon helper script (`make-icns.sh`).

For packaging details, see the files in `packaging/`, `snap/`, `debian/`, and the GitHub workflows.

</details>

---

## 💻 Command line options

Prefer the terminal? LucidGrasp has a small CLI too.

```bash
# Launch the app
./LucidGrasp

# Search from the command line
./LucidGrasp --cli <library> <query> [threshold%]

# Force a fresh index
./LucidGrasp --cli --reindex <library> <query> [threshold%]

# Run the built-in self-test
./LucidGrasp --selftest

# Reset prompts/settings helpers
./LucidGrasp --reset-legal-agreement
./LucidGrasp --reset-donation-nag
```

> [!TIP]
> `--selftest` is a quick way to confirm your build works. It uses a synthetic test set and needs no network and no display.

---

## 🔒 Privacy & safety

LucidGrasp is built to be straightforward about your data.

- ✅ Local indexing and local searching happen on your machine
- ✅ No image library upload for normal local search
- ✅ Update checks only look for a newer release (and can be turned off)
- ✅ Surface Scan only contacts providers you configure and only when you run it

Read the full details here:

- [**Privacy Policy**](PRIVACY.md)
- [**Terms**](TERMS.md)
- [**Security**](SECURITY.md)
- [**Legal**](LEGAL.md)
- [**Acceptable Use**](ACCEPTABLE_USE.md)

---

## 🗺️ Project direction

LucidGrasp started with a strong local search engine. The long-term direction is to make visual lookup more powerful while keeping the tool practical and transparent.

- **Now:** fast local similarity search
- **Next:** stronger web lookup workflows through provider APIs
- **Later:** deeper discovery/verification tooling for research and investigation use cases

---

## 🤝 Contributing & support

Contributions, bug reports, and feature ideas are welcome.

- 📘 [Contributing guide](CONTRIBUTING.md)
- 🆘 [Support](SUPPORT.md)
- 🐛 [Report an issue](https://github.com/dialga-cmd/LucidGrasp/issues)
- 💬 Use the in-app **Help** menu for quick links

If LucidGrasp saves you time, consider giving the repo a ⭐

---

## 📄 License

LucidGrasp is released under the [**MIT License**](LICENSE).

---

<div align="center">

**Made with C++ · OpenCV · Qt6**

<sub>Find the match. Skip the endless scrolling.</sub>

</div>
