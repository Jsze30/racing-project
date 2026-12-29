# Rules for agents

## Clean up after yourselves

Old game copies, builds and test footage once grew to 590 GB and filled the Mac.
These rules apply to the lead and to every worker, and every worker's brief needs a cleanup step.

### Make less

- Share one build where you can, and make a full copy of the game only when a worker needs its own.
- Copy with `cp -c` so unchanged files share space, and leave out `Artifacts`, `Binaries`, `Intermediate` and `Saved` unless you need them.
- Record only the frames you need, and turn raw frames into a small video or a few pictures right away.

### When a job is merged or dropped

1. Check that its commits and edits are in `main`, and save anything else worth keeping as a small patch with a short note.
2. Delete its copy, builds, raw frames, test videos and logs.
   The job is not done until they are gone.
3. For a dropped idea, keep only the patch, the note and one or two pictures.

### After every release

- Keep the current build and one backup of the previous version.
- Delete older builds, staged and cooked output, and the work folders of the release in `Saved`.
- Keep test footage only if the trailer, the website or a current check uses it.
- Report the size of the project.

### Treehouse slots

- `treehouse return` frees a slot but leaves its files on the disk.
- To get the space back, run `treehouse prune`, read what it lists, then run `treehouse prune --yes`.
  Use `treehouse destroy` for a single slot.
- Look for unsaved work and ignored files in a slot before you remove it.
- Touch only the slots of this project, and never use `--all` or `--global`.

### Limits

- Keep the project and its slots under 100 GB together.
- Check the free space with `df -h` before you start a batch of workers or a full build.
- Below 100 GB free, clean up first.
- Below 50 GB free, make no new copies and tell the owner.

### Before you delete

- Make sure that no process, worker or script that stays uses the files, and search those scripts for the path.
- Never delete `.git`, uncommitted work, the only copy of something, the owner's saves, or footage the trailer still needs.
- If you are not sure, ask the owner.
