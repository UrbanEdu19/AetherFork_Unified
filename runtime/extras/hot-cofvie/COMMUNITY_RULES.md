# Community rules

These rules apply to the repository, its issues, pull requests and discussions, and to anything shared as part of or
alongside Hot CofVIe. Breaking them gets content removed and can get you banned from the project.

## 1. Adults only, and the content limits

- You must be 18 or older (or the age of majority where you live, if higher) to use, discuss or contribute.
- Every character involved is an adult. Jason and Lucia are adults in the game.
- No non-consensual or coerced acts.
- No sexual content tied to violence, death or injury.
- No real people: no likenesses, names, voices or photos.
- No bestiality.
- No explicit images or videos in the repository, in issues or in pull requests. Describe problems in words and
  numbers; the tools print measurements for that (the report of `tools/pose_builder.py`).
- Mark anything you share elsewhere as NSFW.

## 2. No game files, ever

The mod must build everything it needs from the player's own copy of each game, on their machine.

**Never add, attach or link** any of these:
- **Game files**, of GTA VI, GTA V or any other game: archives, models, textures, animations, audio, text, scripts,
  executables.
- **Anything decrypted, extracted or converted from them.** That includes:
  - skeleton or animation JSON;
  - the animation catalogues;
  - `.viap` patches;
  - `.ycd` or JSON exports;
  - screenshots of game data.
- **Keys, key files or anything that unlocks game files.**
- **Ways to get a game you don't own:** copies, cracks, leaked builds, download links, "where to find it" hints.

What *is* allowed:
- Our own code.
- Our own text and configuration: names we wrote, scene settings.
- Facts like a hash value or an offset, needed to find something in the player's own files.

**One exception: the people's portraits.** The phone apps show a picture of each person
(`scripts/hotcofvie/portraits/`). These are pictures of game assets, modified and reused as profile pictures; they
are of no use on their own and nothing of the game can be rebuilt from them. They are allowed in that one folder
only: JPEGs, each under 320 KB, without metadata, of adult characters, none explicit (rule 1 stands).
`tools/check_repo.py` enforces the folder, the format and the sizes. Any other picture of game content is still
refused, and so is everything else in this section.

**Motion capture** (`.bvh`, `.fbx`) is not game data, but it is someone else's work under its own license. It
stays out of git as well: players download it themselves. A link to where it is offered for free is fine.

Generated files belong in the git-ignored `data/` folder or in the game folder. They never go into git.

## 3. Credit and licenses

- **Licensing your contribution:** it is licensed GPL-3.0-or-later, like the rest of the project.
- **Code or knowledge from someone else:** it must be license-compatible and **credited**: in
  [CREDITS.md](CREDITS.md), and in a `README.md` next to any copied files. Give the origin URL, the exact commit,
  the license and the authors.
- **Copying a small part:** if a project would otherwise become a whole dependency, copying just that part into
  `third_party/<project>/` is fine, and often better. Keep the copy unchanged where you can, say what you changed,
  and keep the original license file with it.
- **Forbidden sources:** no code from closed or proprietary sources. No decompiled game code.

## 4. Safety and trust

- **No binaries in git.** Everything builds from source. The exceptions are pictures: the project's logo
  (`HotCofVIe.png`), the README's screenshots (`images/`) and the people's portraits (section 2).
- **No hidden behaviour:** no obfuscated code, no network access, no telemetry, nothing that runs without the
  player starting it.
- **Research tools stay out of player builds:** anything that writes game memory beyond what a feature needs, or
  calls arbitrary natives, only builds with `-DHOTCOFVIE_DEV=ON`, and dev builds are never shared as releases.
- **Single player only.** Nothing for online play, no cheats for multiplayer, nothing that touches other players.
- **Report crash risks:** say so in the pull request if a change can crash the game. Fix crashes before new features.

## 5. Privacy

- **Keep personal data out:** no real names, email addresses, account names, save files or machine-specific paths
  (`C:\Users\<you>\...`) in commits, files or issues. Use placeholders like `<game>`.
- **Don't share other people's data:** not their saves, their logs, or their personal details.

## 6. How we treat each other

- **Respect:** no harassment, hate, threats or personal attacks.
- **No doxxing:** don't share anyone's personal information.
- **No pressure on other modders:** don't push for releases, features or support.
- **Credit fairly:** never pass off others' work as yours.
- **Disagree in good faith:** argue about the work, not the person.

## 7. Reporting and moderation

Report a problem to the maintainers in an issue. For anything sensitive, use a private message on the hosting site.
Maintainers can:
- edit or remove content;
- close issues and pull requests;
- revert commits;
- ban people who break these rules.


## Contribution checklist

- [ ] Builds (`cmake --build build --config Release`) and the selftests pass (`ctest --test-dir build -C Release`).
- [ ] `git status` shows no game files and nothing generated from them. `data/` and `*.viap` are ignored on purpose.
- [ ] Animation changes: the report of `tools/pose_builder.py` (or, for the legacy GTA V scenes,
      `tools/legacy/anim_qa.py`) shows no new clipping, pops or bent-back wrists, and the numbers are in the pull
      request.
- [ ] New third-party code or knowledge is credited (CREDITS.md and `third_party/<project>/README.md`).
- [ ] No personal paths, names or data.
