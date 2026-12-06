# Release notes

Every release needs a notes file here named after its tag, e.g.
`v1.1.0.md`. The release workflow publishes it as the release description,
and stops before building if it's missing.

Keep notes short and written for players, not developers: what's new or
fixed in plain words, and anything they need to do. Use this layout and
leave out sections with nothing in them:

```markdown
One sentence on what this release is about.

## What's new
- ...

## Fixes
- ...

## Before you update
- Anything players need to know or do (none for most releases).

**Download:** `ioq3-<tag>.dmg` below. Drag ioquake3.app to Applications.
```

To release: add the notes file, commit it, then push the tag:

```sh
git tag -a v1.1.0 -m v1.1.0
git push origin v1.1.0
```
