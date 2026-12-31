---
id: 0167
title: The games' clock is an hour behind where the time zone has moved
status: resolved
symptom: a save's time on file select reads an hour earlier than the computer's clock
state_items: S012
tags: [core, clock]
created: 2026-12-31
updated: 2026-12-31
---

# The games' clock is an hour behind where the time zone has moved

Seen 2026-12-31 on macOS with the v0.18.0 draft, in Turkey's time zone: the time file select shows a save with is an hour behind.

## Cause

The core gave the console local time as the time since 2000 in the host's zone, taking today's offset for one end of the span and
2000's for the other. A zone whose offset has moved since 2000 (Turkey's was two hours and is three) loses the difference. Every
system is affected, not macOS alone.

## Fix

Core fork 17f2b8866 (`src/core/hle/kernel/shared_page.cpp`) takes both ends in today's offset. A small program with the same
arithmetic gave local time in six time zones, before and after summer time.

Seen in the app at UTC+3 in Turkey's zone: a save made at 04:16 read 03:16 with the core before it, and one made at 04:31 reads 04:31
(`inputtest touch-tabs`). For the version after v0.18.0.
