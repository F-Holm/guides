# 11 · Exercise: a website and its parts

## Dependencies

- `git` ≥ 2.40: `sudo apt install git` (Debian/Ubuntu), `sudo dnf install git git-subtree` (Fedora), `brew install git` (macOS)

## Goal

Maintain a website that uses two submodules: update one, correct it, and remove the other. Then add a third component as a subtree.

## Setup

```sh
/path/to/guides/git/11-submodules-and-subtrees/starter/setup.sh web
cd web/site
export GIT_ALLOW_PROTOCOL=file      # because the "server" is a folder
```

`web/server` has four bare repositories: `site`, and the components `theme`, `widgets` and `parser`. Each component has two versions, with the tags `v1` and `v2`. `web/site` is a clone that somebody made without knowing about the submodules.

## Requirements

Everything happens in `web/site`.

1. Make the files of the submodules appear.
2. Update `theme` to `v2`, and commit it.
3. In `theme`, add a line `footer: 1px` to `theme.css`. Commit it as `Fix the footer` in the branch `main` **of the theme**, and publish it. The site uses the new commit.
4. Remove the submodule `widgets` completely: also from `.git/config` and `.git/modules`.
5. Add the version `v1` of `parser` in `vendor/parser`, as a subtree, without bringing its history. Then, in another step, update it to `v2`.
6. Push the site.

## How to check it

The checker makes a new clone with its submodules, as a colleague would do:

```console
$ cd ../..
$ /path/to/guides/git/11-submodules-and-subtrees/starter/check.sh web
ok    a new clone with its submodules works
ok    site is pushed
ok    site has nothing pending
ok    the only submodule is theme
ok    .gitmodules only mentions theme
ok    theme is the version 2, with the correction
ok    the correction is on main, in theme's server
ok    site points to that commit
ok    nothing is left of widgets
ok    parser is normal files
ok    parser is the version 2
ok    it came with git subtree, in two steps
ok    the history of parser is not in site
All correct.
```

[`solution/solve.sh`](solution/solve.sh) has the commands.

## Questions

1. What does `git show` print for the commit of step 2? And with `--submodule=log`?
2. In step 3, what would a colleague see if you pushed the site and not the theme? Provoke it.
3. After step 4, do the commits that used `widgets` still work in a new clone? What do they need?
4. Where is it written that `vendor/parser` comes from `server/parser.git`? And its version?
5. A colleague pulls your changes, and `git status` says `theme (new commits)`. What happened, and what should they do? What should they **not** do?

## Stretch goals

- Correct something in `vendor/parser`, and send it to `server/parser.git` as a branch, with `git subtree push`.
- Convert `theme` from a submodule to a subtree.
- Clone `site` with `--recurse-submodules --shallow-submodules`. What is different in `theme`?
