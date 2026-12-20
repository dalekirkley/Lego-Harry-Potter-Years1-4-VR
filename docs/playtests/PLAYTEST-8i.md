# PLAYTEST-8i — Green ring on the barrel (again), cinema screen speed, fast-forward

Setup: nothing to change. If you feel warm, sweaty or dizzy, stop and take an hour off.
Snapshot: hold the left grip and click the left stick (you feel a short buzz).

1. In the Leaky Cauldron, aim at the barrel and select it so the green ring shows. Close one eye, then the other. Is the ring on the barrel in both eyes now?
2. If either eye is still wrong, take a snapshot while the ring shows.
3. Is the blue ring still on target?
4. When a scripted event or cutscene starts (you lose control), does the cinema screen appear quickly enough?
5. When it ends (you get control back), does the cinema screen go away quickly enough?
6. Walk through a few doors or into another area. Does the cinema screen ever flash up when it shouldn't?
7. During a story cutscene, hold A. Does it fast-forward?

Also: last session the game crashed about a minute after your snapshot, while loading after a cutscene. If you remember what you did just then (for example quitting, or going through a door), tell me.

Results:
- 2026-12-16 (user): 1 "green ring is right in both eyes now". Other items not reported.
- 2026-12-16 (user): 7 "it does not fast forward during in game cutscenes. I want these to be fast forwardable regardless of having seen them or not. Its only the intro, start menu and spinning cauldron loading screens that should not fast forward". Log: in-level cutscenes are 16 views / 8 cameras, which the rule did not cover. Fixed (cutscene.fast_forward_story_only now includes them). Items 4-6 not reported yet.
- 2026-12-19 (user): "currently pushing the button normally doesn't work." Log 09:39: A held in the story cutscene right after loading, before control had been given once; fast-forward was blocked until then. Fixed (D-047). Items 4-6 moved to PLAYTEST-8j.
