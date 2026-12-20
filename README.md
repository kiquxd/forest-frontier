# Forest Frontier

## What is it

A single-player, turn-based strategy game for **macOS and Linux**. Start with one forest town and build a state through trade, diplomacy and exploration.

## Features/Gameplay

Give residents orders, connect towns by road and send expeditions across oceans and up mountains. Plan at your own pace, then watch 30 seconds unfold with each turn.

[Illustrated manual](MANUAL.md) · [In-game field manual (F1)](content/manual.md)

[![Knowledge map with skill seals and highlighted dependencies](screens/design-knowledge.png)](screens/design-knowledge.png)

| Main menu | Town planning |
| --- | --- |
| [![Start a new world](screens/readme-home.png)](screens/readme-home.png) | [![Review a governor's plan](screens/readme-towns.png)](screens/readme-towns.png) |
| **Production** | **Trade** |
| [![Choose a workshop recipe](screens/production.png)](screens/production.png) | [![Inspect a signed supply contract](screens/readme-award.png)](screens/readme-award.png) |
| **Founding a state** | **Field manual** |
| [![Choose a founding trait and banner](screens/readme-newgame.png)](screens/readme-newgame.png) | [![Read the mining chapter](screens/readme-manual.png)](screens/readme-manual.png) |

### Current limits

Movement orders are local, translations are incomplete and older saves are unsupported. [Full list](MANUAL.md#current-limits)

## Installation

Check the [build requirements](MANUAL.md#requirements), then run:

```sh
git clone https://github.com/kiquxd/forest-frontier.git
cd forest-frontier
./scripts/install.sh
./scripts/run.sh --no-model
```

## Tech Stuff

C++20 · raylib 5.5 · CMake · [Optional local dialogue model](MANUAL.md#optional-local-model) · [Developer reference](MANUAL.md#developer-reference)
