# License scope and provenance

The [WA2 Noncommercial + NO CLAUDE License 1.1](LICENSE) covers the project's
original code and documentation, including those portions in compiled and
modified versions. This custom source-available license retains Section 2 of
[The Shop's MITNC-1.0](https://github.com/the-shop/mitnc/blob/main/LICENSE)
and limits the grant to noncommercial use. Redistributors must include the
copyright notice and full license and preserve the conditions in Sections 2–4.

**Keep original game files separate from the port.** Players must obtain
WHITE ALBUM2 and Special Contents resources lawfully and use them within
their rights. Section 4 prohibits bundling original executables, PAKs or
extracted game assets with this project or modified versions, even for free.
You bear responsibility under applicable law for your own violations,
including unauthorized acquisition, use or redistribution of game files.

Copies previously distributed under the
[MIT license for r0.2.129](https://github.com/dorakyuraduang/whitealbum2-Android/blob/r0.2.129/LICENSE),
[MITNC-1.0](https://github.com/dorakyuraduang/whitealbum2-Android/blob/5830cbdf0f4df67e06b13288f951ee2d60f4229c/LICENSE)
or the [WA2 license 1.0](https://github.com/dorakyuraduang/whitealbum2-Android/blob/6d0bfa490407cfd717ce53be67c2fffb745bce46/LICENSE)
retain their original terms.

Dependencies retain their own notices. The project license grants no rights
to WHITE ALBUM2, its executable, translation patches, scripts, music, artwork,
fonts, videos, save files or trademarks. This unofficial project has no
endorsement from the game's rights holders.

Generated translations of game functions, cached analysis, initial executable
memory and raw instruction snapshots are separate game-derived inputs. They
are intentionally omitted from the public source repository and fall outside
the project license, even when present in a local development checkout.
You must supply authorized inputs and game resources yourself to build or run a host.

The checked native replacements preserve observed function contracts. The
project does not claim authorship of the original game's code or algorithms.
No new executable analysis is performed by the shared-source build workflow.

The selected runtime files under `tools/WindowsRecompTool-main/` retain
`Copyright (c) 2026 WinRecomp contributors` and their own MIT license. Local
changes to the allocator and compatibility runtime are provided under the same
license; see the upstream notice alongside those files.

SDL, MojoShader, stb_vorbis and FFmpeg retain their own licenses. See
[THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). LGPL obligations apply to
linked FFmpeg builds independently of the project license.

The separately licensed main-story caption data from nxs7's
WA2-CHS-Subtitle-Patch is included under its upstream MIT terms, preserved in
`third_party/wa2_subtitles/LICENSE`. This explicit grant covers that imported
caption file only; it does not grant rights to other translation patches or
game assets. SpecialContents subtitle data is excluded. The small caption
bitmap charset uses AOSP Droid Sans Fallback under its separately preserved
Apache 2.0 font notices.

The Android package embeds the English audio-only captions from the Todokanai TL
English Patch v1.0.3.0. The build verifies the exact `subtitles` file against the
publisher's [installer manifest](https://github.com/TodokanaiTL/WA2EnglishPatch/blob/v1.0.3.0/src/WA2.iss).
The package includes the publisher's [BSD 3-Clause license](third_party/todokanai/LICENSE).
