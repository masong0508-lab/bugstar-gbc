# Bugstar GBC development instructions

The owner requested continued development directly on `main` on 29 November 2026.

- Work from the latest `main`, commit reviewed changes, and push to `main` without opening new pull requests unless the owner asks for one.
- Use ordinary fast-forward pushes. If the remote advances, inspect and integrate the new commits before pushing; do not force-push over other work.
- Preserve existing gameplay, recovered content, original historical refs, and save compatibility. Recover older features selectively when their assumptions conflict with the current game.
- Use the project's pinned GBDK 4.5.0 toolchain. Check actual WRAM ownership and ROM-bank/stack reports when adding state; preserve the existing memory gates.
- Verify changed behavior with production-code tests, the ROM build, and relevant emulator checks. Distinguish emulator evidence from physical-console/link-cable testing.
- Record changes, remaining work, and the exact build revision in project documentation so another session can continue without discarding progress.
