# YouTube transcription in the Omarchy window

## What we tested

Whether the Qt Quick app could submit a YouTube link to the local API and show
the finished transcript while its window was visible without keyboard focus.
The manual test used a video described as about 16 minutes long.

## Result

**The local API returned a transcript. Polling paused while the visible
window lacked focus, and the result appeared when focus returned.**

After the fix, the app continues polling while the window is visible without
focus. It pauses when the window is hidden, minimized, or suspended. The
desktop tests covered submitting, displaying, and copying a transcript, plus
resuming polling of the same job. The manual check evaluated the UI behavior.

[Desktop tests](../apps/desktop/tests/knowledge-ingest_tests.cpp) ·
[Local API setup](../README.md#run-the-local-prototype)
