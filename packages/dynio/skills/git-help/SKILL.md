---
name: git-help
description: Says which Git commands do what you want, and how to undo something.
words: how do/can i/we undo/revert/amend/squash/rebase/unstage/stash * commit/commits/merge/push/rebase/changes/branch/file, how do/can i/we * in/with git, how to * in/with git, how to undo/revert/amend/squash/unstage * commit/commits/merge/push/rebase, undo last/latest commit/merge/push/rebase, git help, help with git, git how do/to, cara membatalkan/mengembalikan/menggabungkan/menghapus/mengubah * commit/merge/branch/push/rebase, cara membatalkan/mengembalikan/menggabungkan/menghapus/mengubah commit/merge/branch/push/rebase, gimana/bagaimana cara * di/pakai/dengan git, gimana/bagaimana * di/pakai/dengan git, cara * di/pakai/dengan git
gives: text
most: 350
---
Say how to do it in Git. First one sentence on what will happen, then the commands, one per line, then one sentence on what could be lost.

Safe ways:
- Undo the last commit, keep the work: git reset --soft HEAD~1
- Undo a commit that was pushed: git revert COMMIT
- Change the last commit: git commit --amend (only before the push)
- Take a file out of the next commit: git restore --staged FILE
- Throw away changes in a file: git restore FILE (they are gone)
- Put work aside: git stash, and back: git stash pop
- Find a lost commit: git reflog, then git switch -c rescue COMMIT
- Stop a merge or a rebase: git merge --abort, git rebase --abort
- Push after a rebase: git push --force-with-lease, never --force

Warn clearly before reset --hard, clean and a forced push. If it matters whether it was already pushed, give both ways.
