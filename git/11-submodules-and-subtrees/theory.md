# 11 · Submodules and subtrees

## Goals

- Use one repository inside another, with a submodule and with a subtree.
- Update, change and remove them.
- Choose between the two, or neither.

## First, the alternative

If the language has a package manager, use it: Cargo, Maven, npm, pip, Conan. It handles versions, and dependencies of dependencies. Submodules and subtrees are for what it does not cover: code without packages, shared configuration, test data, documentation themes.

## Submodules

A submodule is a **pointer**: "in this folder goes that repository, at exactly this commit". The outer repository, or *superproject*, stores the URL and the hash, and no files.

```console
$ git submodule add https://example.com/lib.git libs/lib
$ cat .gitmodules
[submodule "libs/lib"]
	path = libs/lib
	url = https://example.com/lib.git
$ git commit -m "Add the library"
$ git ls-tree HEAD:libs
160000 commit 3357a459458bb398b9e322a2c5fab5073194ad30	lib
```

It is an entry in the tree (exercise 02) with the mode `160000`, whose hash is a commit of **the other** repository.

### Cloning

```console
$ git clone app copy && cd copy
$ ls -A libs/lib                       # empty!
$ git submodule status
-3357a459458bb398b9e322a2c5fab5073194ad30 libs/lib
$ git submodule update --init
Submodule path 'libs/lib': checked out '3357a459458bb398b9e322a2c5fab5073194ad30'
```

The `-` means "not initialized", and a `+` would mean "at another commit". `git clone --recurse-submodules` does it all at once. `git pull` does not update the submodules either, so:

```sh
git config --global submodule.recurse true      # pull, switch, etc. also update the submodules
```

### Updating to a new version

The folder is a complete repository. Go to the version that you want, and record the new pointer outside:

```console
$ cd libs/lib && git fetch && git switch --detach v2 && cd ../..
$ git status -s
 M libs/lib
$ git diff --submodule
Submodule libs/lib 3357a45..a6cfe7e:
  > Version 2
$ git commit -am "Update the library to v2"
```

`git submodule update --remote` goes to the last commit of the remote's branch, for all the submodules.

### Changing it

After `submodule update`, the submodule has a **detached `HEAD`**. Create or choose a branch before you commit there. Then the order matters:

1. commit and push in the submodule;
2. commit the new pointer, and push, in the superproject.

If you forget the first push, your colleagues receive a pointer to a commit that does not exist on the server: `fatal: remote error: upload-pack: not our ref`. To avoid it:

```sh
git push --recurse-submodules=on-demand     # pushes the submodules first
git config push.recurseSubmodules check     # or: refuse, if something is missing
```

### Removing

```sh
git submodule deinit libs/lib        # empties the folder, and removes it from .git/config
git rm libs/lib                      # removes the entry, and its part of .gitmodules
rm -rf .git/modules/libs/lib         # the repository, which git rm keeps
git commit -m "Remove the library"
```

## Subtrees

`git subtree` copies the files into a folder of yours, in a merge commit. For whoever clones, they are normal files: nothing to install, nothing to learn.

```console
$ git subtree add --prefix=vendor/lib https://example.com/lib.git v1 --squash
Added dir 'vendor/lib'
$ git log --oneline --graph
*   93e7b77 Merge commit 'e690f2a83aae6cfd9b30273360d1ca10926f6e37' as 'vendor/lib'
|\  
| * e690f2a Squashed 'vendor/lib/' content from commit a6cfe7e
* d9cfb05 ...
```

`--squash` puts all the history of the library in a single commit. Without it, all its commits become part of yours. Be consistent: if you add with `--squash`, pull with `--squash`.

| | |
|---|---|
| Update | `git subtree pull --prefix=vendor/lib URL v2 --squash` |
| Send your changes back | `git subtree push --prefix=vendor/lib URL my-branch` |
| Remove | `git rm -r vendor/lib` |

`pull` is a merge: if you have changed the same lines, there will be conflicts, and your changes are kept. The URL is not recorded anywhere, so write it in a README, or in a script.

## Which one?

| | Submodule | Subtree |
|---|---|---|
| In your repository | a pointer | a copy of the files |
| Cloning | needs an extra step, and access to the other server | nothing special |
| The exact version | visible, in one line | in the message of the merge |
| Changing the library | a commit in each repository | a normal commit, and `subtree push` |
| Mistakes by people who do not know about it | common | rare |
| Good for | large or private parts, that a team develops separately | small parts, that rarely change |

## Debugging tips

- **An empty folder, or a build that does not find its files**: `git submodule update --init --recursive`.
- **`libs/lib (new commits)` in `git status`, and you did not touch it**: after a pull, your copy is older than the new pointer. Run `git submodule update`. If you run `git add` instead, you undo your colleague's update.
- **`(modified content)`**: there are changes that are not committed **inside** the submodule.
- **`fatal: transport 'file' not allowed`**: for security, Git does not clone submodules from local folders. In an exercise, `export GIT_ALLOW_PROTOCOL=file`.
- `git submodule foreach 'git status -s'` runs a command in each one.
- The URL has changed: edit `.gitmodules`, and run `git submodule sync`.

## Common pitfalls

- `git add .` with an outdated submodule.
- Committing in the submodule without a branch, and losing the commit in the next `submodule update`.
- URLs with SSH, when the CI server only has HTTPS. A relative URL, such as `../lib.git`, uses the same protocol as the superproject.
- Cloning a repository into a folder of another one, and adding it: Git warns about an "embedded repository", and records a pointer without a URL. Nobody else can use it.

## Further reading

- *Pro Git*, chapter 7.11, "Submodules"
- `git help submodule`, `git help gitsubmodules`, `git help gitmodules`, `git help subtree`
