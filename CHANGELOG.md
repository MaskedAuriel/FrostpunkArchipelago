# Changelog

## 1.0.2 — 2026-12-02

### Added
- **Turbo game speed**: a 4th speed button (orange, right of *Very fast*)
  runs the game at 8× *Very fast*. The *Increase game speed* key at
  *Very fast* also switches to it; any other speed choice leaves it.
- The game no longer drops back to normal speed on its own (start of a day,
  weather / storm, closing the world map, dilemma bubble, research done,
  first research building). After a cutscene, the previous speed comes back.
  Your own pauses and the end of a game are unchanged.

### Fixed
- **Scouts and older saves**: loading an earlier save of the same game no
  longer gives the scouts checks they picked up after that save. The scouts
  now carry exactly what they carried when the save was made (only for saves
  made with 1.0.2 or later).
- **Archipelago saves in the load menu**: the list of the session's saves is
  now refreshed when you connect to another slot or seed, and the mod waits
  for the session to be known before filtering the list.
- **Stability**: received items, messages, convoys and other Archipelago
  actions are now applied once per frame on the game's own thread, also while
  the game is paused (they used to wait for the game to resume). Several
  crash causes found in a code review were removed, notably around loading a
  save while items were being delivered.
- More details in the log about the session's saves, to help with bug
  reports.

### Compatibility
- The apworld is unchanged except for its version number: seeds generated
  with 1.0.1 work with 1.0.2.

## 1.0.1 — 2026-11-25

### Added
- **New YAML option `random_scenarios`** (0–6, default 0). Set it to N to
  get N scenarios **drawn at random** for your slot, from the scenarios listed
  in `scenarios` (from all six if the list is empty). A fixed
  `starting_scenario` is always included and counts in N. With 0, nothing
  changes: the slot holds the scenarios listed in `scenarios`.
  If you don't own *The Last Autumn* and *On the Edge*, list the four base
  scenarios in `scenarios`: an empty list draws from all six.
- The spoiler log now shows the scenarios of each slot (`Slot Scenarios`) and
  its starting scenario (`Slot Starting Scenario`).

### Changed
- Clearer error at generation when `scenarios_to_win` is larger than the
  number of scenarios in the slot: it tells you to list more scenarios or to
  use `random_scenarios`.
- Clearer help for `starting_scenario`: it picks **one** scenario. Weighting
  several values in the YAML picks one of them; it does not add the others to
  the slot.

### Compatibility
- Only the apworld changed: `version.dll` and the icon atlases are the same as
  in 1.0.0. A player still on the 1.0.0 mod can play a seed generated with
  the 1.0.1 apworld.

## 1.0.0 — 2026-11-22

First public release.

- Checks: technologies, laws, story quests and exploration sites in 6
  scenarios (A New Home, The Arks, The Refugees, Fall of Winterhome, The Last
  Autumn, On the Edge).
- Items: progressive technology tiers and laws, scenario unlocks, resources
  and site contents delivered by survivor convoys, temperature rises, traps.
- Goal: win `scenarios_to_win` scenarios of the slot at the difficulty forced
  by the YAML.
- Archipelago connection panel on the main menu, session history panel in the
  HUD, Archipelago icons in the tech tree, the book of laws and on the map.
- Supported game builds: Steam (October 2025) and Epic Games Store (August
  2021).
