---
id: 0145
title: The input tests reach their screens by a command and wait for what the app says
status: planned
created: 2026-12-29
---

# The input tests reach their screens by a command and wait for what the app says

The shared rule since 2026-12-29: a test presses only the input it is about. Everything before that is asked of the owner
the button would call, and a check waits for the state the product reports, never for a time. Several scenarios here still
boot by Start and A presses with waits between them, and fail on a busy computer (the name entry's did, 0144).

- The app's test channel (`test_pad`) gets the commands the scenarios need first: title to file select, a file loaded,
  a menu page opened.
- The app reports each of those states on its log, and the scenarios wait on the report.
- Scenarios change over as they are touched; no pass of its own.
- A scenario that only walks through a place goes as it is met: whoever needs to see the place plays it in the hidden game
  through the harness.
