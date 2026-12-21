# Telegram Desktop

The main goal of this unofficial [Telegram Desktop][telegram_desktop] fork is
to **make multilingual groups easier to follow while keeping the original
messages visible**. In a group where people switch between Russian and
English, you can read the Russian first and hover over a message when you
need help. You only have to turn translation on once for that group.

The fork also keeps more of the conversation clear of floating buttons and
makes it easier to use photos and voice messages in other desktop apps.

## What this fork changes

The comparison is with [upstream Telegram Desktop 7.4.7](https://github.com/telegramdesktop/tdesktop/tree/85d55638476185e9af32aac888371ef9da06cfb9),
the revision recorded in [FORK-BASE](FORK-BASE).

### 1. Read multilingual groups

- **Turn on translation for individual groups.** Open the three-dot menu
  in a group or forum topic and choose **Auto-translate this group**.
  Telegram saves the choice locally for each account and applies it across
  the group's topics. Choose **Stop auto-translating this group** to turn
  it off.
- **Read the original and translation side by side.** Hover over a message,
  including one you sent, to see its translation on the right. The panel
  can move to the left when space is tight. The original stays in place
  and there's no persistent translation bar above the chat.
- **Scroll through longer translations.** The panel matches the height of
  the message text or caption, excluding the sender's name and quoted reply.
  Move the pointer into the panel and scroll to read the rest.
- **Skip translations you don't need.** The fork checks each message
  against your target language and your list of languages to skip. It
  hides the panel for spoilers and when only punctuation, spacing or
  capitalisation changed.
- **Detect short replies locally.** The bundled compressed fastText model
  helps recognise English replies such as “Haven't heard of it” that CLD3
  can misidentify. Telegram's usual detector remains available as a fallback.
  Language detection runs offline. When enabled, group auto-translation
  requests translations from your configured provider before you hover.

### 2. Keep the conversation in view

- **Jump to unread mentions from the header.** In chats and forum topics,
  the `@` button and unread count sit just left of Search, clear of the
  messages. Click to jump to a mention or right-click to mark all mentions
  as read. Screen readers can announce the count.

The following three switches are **on by default**. Each is marked
`[Custom]` under **Settings > Advanced > Experimental settings** and can be
turned off independently.

- **Chats > Move group calls to the chat menu.** Use the three-dot menu
  to start, schedule or join a video chat or live stream when those actions
  are available.
- **Chats > Move personal calls to the chat menu.** In one-to-one chats,
  the **Call** submenu replaces the phone button. Open the three-dot menu
  and choose a voice or video call.
- **Messages > Hide reaction bar.** Right-click a message to open its menu
  without the row of emoji above it. The picker for reaction tags in Saved
  Messages stays available.

### 3. Use messages in other desktop apps

- **Transcribe a voice message with Whisper on Linux.** Right-click a voice
  message you can save, choose **Transcribe with Whisper**, then focus the
  field where you want the transcript pasted. This can be in another app.
  The action appears when the separate Linux Dictation helper is executable
  at `~/Dev/dictation/whisper/transcribe-and-type.py`.
- **Skip the manual audio export.** Telegram reuses downloaded or cached
  audio when possible. Otherwise it downloads a temporary copy and cleans
  it up afterwards. It processes one voice message at a time and reports
  transcription or paste failures.
- **Drag chat photos into apps that expect files.** Alongside the image
  data, Telegram offers a temporary JPEG or PNG through a local file URL.
  When you drop it into another chat, Telegram still treats it as a photo.

### 4. Identify builds and troubleshoot pastes

- **Tell builds apart.** About, the startup log and `Telegram --version`
  show the [fork version](FORK-VERSIONING.md). It tracks the upstream
  version, rebases, history rewrites, fork commits and rebuilds of the same
  commit. Telegram keeps its upstream protocol and update version numbers.
- **Trace a dictation paste.** With debug logging enabled, a trace ID links
  a tagged clipboard read to the paste handler and changes in the message
  field. The trace records text lengths and whether insertion changed the
  field without recording the transcript.

## Build this fork

Follow the [Windows][win], [macOS][mac] or [GNU/Linux with Docker][linux]
guide. At the clone step, use this repository and include its submodules.

```sh
git clone --recursive https://github.com/Terrydaktal/tdesktop.git
```

- **Language detection.** [CMake](Telegram/cmake/lib_fasttext.cmake) fetches
  fastText 0.9.2 and verifies the archive checksum. The build embeds the
  [compressed model and licence notices](Telegram/Resources/fasttext) in
  Telegram, so there's no model to install separately.
- **Build identity.** [fork_version.py](scripts/fork_version.py) reads the
  fork metadata and Git history, or a `SOURCE-VERSION.json` file for an
  exported source tree. During the build,
  [generate_fork_version.py](scripts/generate_fork_version.py) reserves a
  build number and writes the version header. The
  [versioning guide](FORK-VERSIONING.md) explains the generated files and
  how to prepare a source export.

### Where the fork changes live

```text
Telegram/
├── SourceFiles/
│   ├── history/         Group translation, hover panels and chat controls
│   ├── lang/            Language detection for group messages
│   ├── menu/            Whisper transcription
│   ├── chat_helpers/    Dictation paste diagnostics
│   ├── core/            Photo drag files and build identity
│   ├── settings/        Experimental settings
│   └── window/          Chat menus and call actions
├── Resources/fasttext/  Language model and licence notices
└── cmake/               fastText and fork version build rules
scripts/                 Source and build version scripts
```

## Upstream and licence

This fork is based on the [Telegram][telegram] desktop client, which uses
the [Telegram API][telegram_api] and [MTProto][telegram_proto]. The source
is available under [GPLv3 with the OpenSSL exception][license].

<details>
<summary>Official Telegram Desktop downloads, build status and preview</summary>

The badges and downloads below refer to the upstream project. To get the
changes listed above, [build this fork](#build-this-fork).

[![Version](https://badge.fury.io/gh/telegramdesktop%2Ftdesktop.svg)](https://github.com/telegramdesktop/tdesktop/releases)
[![Build Status](https://github.com/telegramdesktop/tdesktop/workflows/Windows./badge.svg)](https://github.com/telegramdesktop/tdesktop/actions)
[![Build Status](https://github.com/telegramdesktop/tdesktop/workflows/MacOS./badge.svg)](https://github.com/telegramdesktop/tdesktop/actions)
[![Build Status](https://github.com/telegramdesktop/tdesktop/workflows/Linux./badge.svg)](https://github.com/telegramdesktop/tdesktop/actions)
[![Built with Depot](https://img.shields.io/badge/Built%20with-Depot.dev-46A75A)](https://depot.dev)

[![Preview of Telegram Desktop][preview_image]][preview_image_url]

### Supported systems

The latest version is available for

* [Windows 7 and above (64 bit)](https://telegram.org/dl/desktop/win64) ([portable](https://telegram.org/dl/desktop/win64_portable))
* [Windows 7 and above (32 bit)](https://telegram.org/dl/desktop/win) ([portable](https://telegram.org/dl/desktop/win_portable))
* [macOS 10.13 and above](https://telegram.org/dl/desktop/mac)
* [Linux static build for 64 bit](https://telegram.org/dl/desktop/linux)
* [Snap](https://snapcraft.io/telegram-desktop)
* [Flatpak](https://flathub.org/apps/details/org.telegram.desktop)

### Old system versions

Version **4.9.9** was the last that supports older systems

* [macOS 10.12](https://updates.tdesktop.com/tmac/tsetup.4.9.9.dmg)
* [Linux with glibc < 2.28 static build](https://updates.tdesktop.com/tlinux/tsetup.4.9.9.tar.xz)

Version **2.4.4** was the last that supports older systems

* [OS X 10.10 and 10.11](https://updates.tdesktop.com/tosx/tsetup-osx.2.4.4.dmg)
* [Linux static build for 32 bit](https://updates.tdesktop.com/tlinux32/tsetup32.2.4.4.tar.xz)

Version **1.8.15** was the last that supports older systems

* [Windows XP and Vista](https://updates.tdesktop.com/tsetup/tsetup.1.8.15.exe) ([portable](https://updates.tdesktop.com/tsetup/tportable.1.8.15.zip))
* [OS X 10.8 and 10.9](https://updates.tdesktop.com/tmac/tsetup.1.8.15.dmg)
* [OS X 10.6 and 10.7](https://updates.tdesktop.com/tmac32/tsetup32.1.8.15.dmg)

</details>

## Third-party

* fastText 0.9.2 and the compressed `lid.176.ftz` model ([MIT and CC BY-SA 3.0](Telegram/Resources/fasttext/NOTICE.txt))
* Qt 6 ([LGPL](http://doc.qt.io/qt-6/lgpl.html)) slightly patched
* OpenSSL 3.2.1 ([Apache License 2.0](https://openssl-library.org/source/license/apache-license-2.0.txt))
* WebRTC ([New BSD License](https://github.com/desktop-app/tg_owt/blob/master/LICENSE))
* zlib ([zlib License](http://www.zlib.net/zlib_license.html))
* LZMA SDK 9.20 ([public domain](http://www.7-zip.org/sdk.html))
* liblzma ([public domain](http://tukaani.org/xz/))
* Google Breakpad ([License](https://chromium.googlesource.com/breakpad/breakpad/+/master/LICENSE))
* Google Crashpad ([Apache License 2.0](https://chromium.googlesource.com/crashpad/crashpad/+/master/LICENSE))
* GYP ([BSD License](https://github.com/bnoordhuis/gyp/blob/master/LICENSE))
* Ninja ([Apache License 2.0](https://github.com/ninja-build/ninja/blob/master/COPYING))
* OpenAL Soft ([LGPL](https://github.com/kcat/openal-soft/blob/master/COPYING))
* Opus codec ([BSD License](http://www.opus-codec.org/license/))
* FFmpeg ([LGPL](https://www.ffmpeg.org/legal.html))
* Guideline Support Library ([MIT License](https://github.com/Microsoft/GSL/blob/master/LICENSE))
* Range-v3 ([Boost License](https://github.com/ericniebler/range-v3/blob/master/LICENSE.txt))
* Open Sans font ([Apache License 2.0](http://www.apache.org/licenses/LICENSE-2.0.html))
* Vazirmatn font ([SIL Open Font License 1.1](https://github.com/rastikerdar/vazirmatn/blob/master/OFL.txt))
* Emoji alpha codes ([MIT License](https://github.com/emojione/emojione/blob/master/extras/alpha-codes/LICENSE.md))
* xxHash ([BSD License](https://github.com/Cyan4973/xxHash/blob/dev/LICENSE))
* QR Code generator ([MIT License](https://github.com/nayuki/QR-Code-generator#license))
* CMake ([New BSD License](https://github.com/Kitware/CMake/blob/master/Copyright.txt))
* Hunspell ([LGPL](https://github.com/hunspell/hunspell/blob/master/COPYING.LESSER))
* zxcvbn-c ([MIT License](https://github.com/tsyrogit/zxcvbn-c/blob/master/LICENSE.txt))
* twidget ([BSD 3-Clause License](https://github.com/TelegramMessenger/twidget/blob/main/LICENSE))
* litehtml ([BSD 3-Clause License](https://github.com/litehtml/litehtml/blob/master/LICENSE))
* Gumbo ([Apache License 2.0](https://github.com/google/gumbo-parser/blob/master/COPYING))
* Nova ([Mozilla Public License 2.0](https://github.com/trynova/nova/blob/main/LICENSE.md))
* FrequencyWords by Hermit Dave ([Creative Commons Attribution-ShareAlike 4.0](https://creativecommons.org/licenses/by-sa/4.0/))

[//]: # (LINKS)
[telegram]: https://telegram.org
[telegram_desktop]: https://desktop.telegram.org
[telegram_api]: https://core.telegram.org
[telegram_proto]: https://core.telegram.org/mtproto
[license]: LICENSE
[win]: docs/building-win.md
[mac]: docs/building-mac.md
[linux]: docs/building-linux.md
[preview_image]: https://github.com/telegramdesktop/tdesktop/blob/dev/docs/assets/preview.png "Preview of Telegram Desktop"
[preview_image_url]: https://raw.githubusercontent.com/telegramdesktop/tdesktop/dev/docs/assets/preview.png

## Upstream acknowledgements

<a href="https://depot.dev">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-dark.svg">
    <source media="(prefers-color-scheme: light)" srcset="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-light.svg">
    <img alt="Depot" src="https://depot.dev/assets/brand/1693758816/depot-logo-horizontal-on-light.svg" width="150">
  </picture>
</a>

[Depot](https://depot.dev) sponsors the upstream project's CI infrastructure.

