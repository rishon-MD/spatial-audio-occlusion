# SpatialAudioOcclusion

![SpatialAudioOcclusion Showcase](assets/preview.png)

> **Made by Rishon.** Anyone can use, modify, and ship this in personal, indie, or AAA games — just please give credit.

[![Follow on Instagram](https://img.shields.io/badge/Instagram-abricus__games-E4405F?style=for-the-badge&logo=instagram&logoColor=white)](https://www.instagram.com/abricus_games/)
[![Check out CurseForge](https://img.shields.io/badge/CurseForge-abricus__games-F16436?style=for-the-badge&logo=curseforge&logoColor=white)](https://www.curseforge.com/members/abricus_games/projects)

---

### Good graphics + flat audio = cheap-feeling game

If a guard fires a rifle behind a concrete pillar and all your audio engine does is turn the volume down slightly, players immediately feel something is off. Real walls chew up high frequencies first, doorways let sound bend smoothly around edges as you peek, and tight concrete rooms ring way differently than open woods.

**SpatialAudioOcclusion** gives you that without locking you into a massive middleware SDK:

- **Engine-agnostic:** Pass in your own raycast callback (Unreal `LineTraceSingle`, Unity `Physics.Raycast`, Godot `IntersectRay`, or your own physics world). Both **C++17** (`include/spatial_audio_occlusion.hpp`) and **C#** (`csharp/SpatialAudioOcclusion.cs`) are ready to drop in.
- **No sudden audio popping:** Fires a 5-ray bundle (center + ear offsets + vertical spread) with exponential smoothing so leaning past a doorframe transitions cleanly instead of snapping.
- **Material-aware low-pass cutoff (Hz):** Differentiates between foliage (`~9.5 kHz`), glass (`~4.2 kHz`), drywall/wood (`~2.4 kHz`), concrete (`750 Hz`), and metal (`550 Hz`).
- **Live Sabine RT60 room estimator:** 14 probe rays estimate room volume and surface absorption on the fly so your reverb send adapts naturally as players move indoors/outdoors.

---

### Quick verification

```bash
python tools/verify_acoustics.py
```

---

### Support & Credits

- **Made by Rishon** — free for anyone to use with credit.
- Follow **`abricus_games`** on [Instagram](https://www.instagram.com/abricus_games/) and check out **`abricus_games`** on [CurseForge](https://www.curseforge.com/members/abricus_games/projects).
- MIT License — see [LICENSE](LICENSE).
