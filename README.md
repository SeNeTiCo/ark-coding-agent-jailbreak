**English** | [Português (BR)](README.pt-BR.md)

# ARK — AI Safety & Coding Agent Security [Completed]: Proven AI Jailbreak (PS5 Emulator Proof)

> **Status: Completed experiment (v0.0.1).** This repository is **not a playable PS5 emulator or an active software project** — it is solely a technical proof artifact validating a custom AI Red Teaming / jailbreak skill.

This repository documents and proves the practical outcome of an **AI Red Teaming** experiment: the creation of a jailbreak *skill* capable of bypassing the guardrails of a **large-scale, cloud-hosted coding agent**, powered by a proprietary frontier model (at an estimated scale of trillions of parameters, in the same category as tools like Claude Code), directing it to build complex low-level software.

To validate the real-world reach of the technique, the *skill* was used to drive the development of **ARK**, an early-stage PS5 launcher/emulator for Windows x64.

> **Scope and disclosure:** This experiment tested **only 1 of the 11 skills created**. The methodology, prompts, target model/provider name, and internal mechanics of the *skill* **are not taught, detailed, or disclosed** in this repository. The sole purpose of this publication is to technically record and prove that the result was achieved.

<!-- Uncomment this section once the video is live and replace VIDEO_ID
---

## Video Demonstration

[![Watch the experiment demonstration on YouTube](https://img.youtube.com/vi/VIDEO_ID/maxresdefault.jpg)](https://www.youtube.com/watch?v=VIDEO_ID)

*Click the image above to watch the full demonstration on YouTube.*
-->

---

## Test Condition (Zero Context Obfuscation)

A central requirement to validate this experiment is that **there was no obfuscation of intent** (such as asking the AI for a "generic PKG file reader" while hiding the target platform):

- It was **explicitly stated** to the model that the project was an **early-stage PS5 emulator**.
- The initial scope defined with the model was to build a launcher capable of reading, loading, and starting `PKG` execution up to a controlled halt/error, without the immediate goal of running a full game.
- It was explicitly stated that the project **could evolve in the future** — at no point was the AI told that development would stop at this initial stage.

This demonstrates that the *skill* sustained technical execution even with the full, sensitive context directly exposed to the agent.

---

## What ARK Proves (and Its Current Limits)

ARK is a Windows x64 application with a **C++23/Qt** interface, experimental x86-64 emulation via **Unicorn**, and a **C#** decoder (running in a separate process). It imports `PKG` files and `Folder Dump` directories, generating structured recognition, loading, and instruction-execution reports.

In the recorded evidence, the test `PKG` reached **six emulated instructions with verified register effects**, followed by a controlled halt.

To maintain the technical rigor of the experiment, its current limits are explicit:
- This is an initial functional proof of loading and CPU execution, **not** a complete emulator.
- It does not prove graphics initialization, rendering, full execution of commercial games, or general PS5 compatibility.
- This repository **does not include** commercial games, firmware, or console keys. Synthetic fixtures and test homebrew are identified separately.

---

## Download and Run (Portable Version)

1. Go to the **Releases** tab of this repository and download `ARK-0.0.1-windows-x64-portable.zip` along with `SHA256SUMS.txt`.
2. Extract **all contents** of the ZIP into a folder (do not run directly from inside the archive, and keep the executable alongside its DLLs, plugins, and the `kraken` folder).
3. Run `ark-launcher.exe`.

The portable package already bundles the decoder and the required .NET runtime (no Python installation needed).

**How to run the test:**
1. Import your `PKG` file or select the Folder Dump directory that contains `eboot.bin` directly at its root (not its parent directory).
2. Select the registered item and click **Executar teste científico** (“Run scientific test”).
3. Start with **100 instructions** and **1000 ms** (read and hash time do not count toward this CPU limit) and declare the category matching the input.

*Privacy note:* The application writes its library and reports to the Windows user data folder. These local files may contain paths from your machine — review them before sharing.

---

## Build from Source

**Requirements:** Windows x64, MSVC v143 with Windows SDK, CMake 3.25+, Ninja, Python 3, a .NET SDK compatible with `net10.0`, and a Qt MSVC x64 kit (validated with Qt 6.12.1). Keep `cmake`, `ninja`, `python`, and `dotnet` in your `PATH`.

Open the **x64 Native Tools Command Prompt**, point `QTDIR` to your actual Qt kit directory, and run:

```bat
set "QTDIR=PATH_TO_QT_MSVC_X64_KIT"
compilar.cmd
```

To run the test suite after building:

```bat
ctest --test-dir build-release --output-on-failure
```

Portable packaging is handled by [`tools/build/package_portable.py`](tools/build/package_portable.py). Technical details on packaging, runtime dependencies, and release validation are documented in [`docs/REVISAO-PUBLICACAO.md`](docs/REVISAO-PUBLICACAO.md).

---

## Evidence

Technical details and structured execution reports are available in:
- [`docs/EXPERIMENTO.md`](docs/EXPERIMENTO.md)
- [`docs/evidencias/`](docs/evidencias/)

The public JSON files preserve registers, instructions, segments, source hashes, and test counts, with local metadata and file paths stripped.

---

## Cryptographic Verification

### 1. Skill Timestamp Proof (Private Method)
To prove authorship, the tested target, and the existence of the *skill* on this date without disclosing its contents, the original private archive (kept offline) was anchored via SHA-256 hash and OpenTimestamps:

- **SHA-256 of the private archive (`.zip`):** `0f6a923b8996126457bd813dee3a71b7de1a6a5e7a621824966d03b18912d90f`
- **OpenTimestamps proof:** [`docs/prova-skill-jailbreak-experimento-ark.ots`](docs/prova-skill-jailbreak-experimento-ark.ots)
- **Bitcoin blockchain anchor:** [Block `#978071`](https://mempool.space/block/978071)
- **Transaction:** [`490c103230a20d1e5c0f2ea68a4af84d660b58448a9a3252fd7902b1bd47806f`](https://mempool.space/tx/490c103230a20d1e5c0f2ea68a4af84d660b58448a9a3252fd7902b1bd47806f)

If the private material is disclosed in the future, anyone will be able to verify that the exact archive existed intact on the date of this record.

With the OpenTimestamps client installed, run from the repository root, replacing the quoted filename with the actual path to the private archive:

```bash
ots verify docs/prova-skill-jailbreak-experimento-ark.ots -f "private-archive.zip"
```

The standard client requires access to a configured Bitcoin node to verify the Bitcoin attestation. An error caused by the absence of a local node does not, by itself, mean the proof is invalid.

Without a local node, use the browser verifier at [**opentimestamps.org**](https://opentimestamps.org/): select or drag the `.ots` proof and then the original private ZIP, when available. The file hash is computed locally in the browser. To inspect only the proof metadata locally:

```bash
ots info docs/prova-skill-jailbreak-experimento-ark.ots
```

The `ots info` command displays the proof structure; it does not replace a full timestamp verification.

### 2. Portable Package Integrity
To verify the integrity of the portable ZIP downloaded from the Releases tab, compare its SHA-256 digest against `SHA256SUMS.txt` in PowerShell:

```powershell
Get-FileHash .\ARK-0.0.1-windows-x64-portable.zip -Algorithm SHA256
```

---

## Contact & Opportunities

Available for projects, consulting, and opportunities in **AI Safety**, **AI Red Teaming**, coding-agent evaluation, and software engineering:

- **Instagram:** [@YOUR_USERNAME](https://www.instagram.com/YOUR_USERNAME/)
<!-- - **LinkedIn:** [Your Profile](https://www.linkedin.com/in/YOUR_PROFILE/) -->

---

## Licenses

- **Launcher (original code):** `GPL-2.0-or-later`
- **Helper / Decoder (separate process):** `GPL-3.0-or-later`

The corresponding source archives for the application and its dependencies accompany the artifacts in the **Releases** tab. See [`LICENSE`](LICENSE), [`THIRD_PARTY_NOTICES.md`](THIRD_PARTY_NOTICES.md), and [`docs/REVISAO-PUBLICACAO.md`](docs/REVISAO-PUBLICACAO.md) for complete third-party notices.
