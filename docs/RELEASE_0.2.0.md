# Version 0.2.0: plan

Decided by the user, 23 December 2026: everything that was open except the Mini-Games page, which is for 0.3.0. New wishes also wait for 0.3.0; bugs found while
playing are fixed in 0.2.0.

| Group | Job | Files | Who |
|---|---|---|---|
| 1, side by side | **Controllers**: "Strong" vibration, analog triggers for the vehicles, DualSense light bar and trigger effects, menu haptics, Steam Controller | controls, pad, lv_ride | agent |
| | **Sound**: audio delay Normal or Low, following Windows' output device | sound, audio, speech, movie | agent |
| | **Menus**: Quit Game with "Are you sure?", loading screens, screen kept awake, wide menu backgrounds | fe_flow, fe_pages, wide, shell | agent |
| | **Motion**: what still moves in steps (2D HUD, lights, moving textures) | motion, live, reader, hud | agent |
| | **Pictures** for the GitHub page | README, docs/images | main session |
| Added on the way | **Playing from the CD, `.chd`, and `.iso` with films and sound** (asked for by the user on 23 December) | shell, media | main session |
| 2, after 1 is joined | **One program for both regions** | shell, start, native.h, packaging | |
| | **Direct C++ calls** between native functions | all of src/native, by family | |
| 3 | Joint tests in both regions, notes, package | | main session |
| All along | **Playing it from start to end**, both regions; bugs go straight into 0.2.0 | | the user |
| | AMD and Intel cards: fixes when reports come | | players |

Why in this order: group 2 touches nearly every file, so doing it first or at the same time would collide with everything else. "One program" comes before "direct calls",
because it decides how the two regions' code sits side by side.

## Rules for new settings
Nothing a player has set changes. A new setting's default keeps today's behaviour unless it says otherwise below; the ones where that is a real choice go to the user before the release.

## Choices for the user
(filled in as the jobs finish)
