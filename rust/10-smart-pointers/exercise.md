# 10 · Exercise: `vfs`, an in-memory file system

## Dependencies

- Rust ≥ 1.88 with `cargo`, `clippy` and `rustfmt` (see [exercise 01](../01-cargo-basics/exercise.md#dependencies))
- `rust-gdb` and `valgrind` for the debugging part: `sudo apt install gdb valgrind`

## Goal

Build a file system that lives in memory, with a small shell to drive it. Each smart pointer has a clear job:

| Pointer | Job |
|---------|-----|
| `Rc<RefCell<Dir>>` | directories, shared by the tree and the current directory |
| `Weak` | a directory's pointer to its parent |
| `Rc<File>` | files: a hard link is one more `Rc`, so the link count is the strong count |
| `RefCell`, `Cell` | a file's content and its read counter |
| `Box<dyn Fn>` | the shell's table of commands |

## Requirements

1. **The tree:**
   - `Dir { name, parent: Weak<RefCell<Dir>>, entries: BTreeMap<String, Node> }`;
   - `File { content: RefCell<String>, reads: Cell<u64> }`;
   - `enum Node { Dir(Rc<RefCell<Dir>>), File(Rc<File>) }`;
   - `Fs { root, cwd }`.
2. **Paths:** absolute (`/a/b`) or relative to `cwd`, with `.` and `..`. The root's parent is the root.
3. **Operations**, each returning `Result<_, String>` with a clear message:
   - `mkdir` (and `mkdir -p`);
   - `write`: creates the file, or replaces its content, which every link sees;
   - `cat`: counts the reads;
   - `ln TARGET LINK`: a hard link;
   - `rm` (and `rm -r`): refuses a non-empty directory, and a directory that contains `cwd`;
   - `mv`: renames, or moves into a directory. It refuses to move a directory into itself or below itself, and updates the parent pointer;
   - `cd`, `pwd`, `ls`;
   - `stat`: size, link count and reads for a file; strong and weak counts for a directory;
   - `tree`;
   - `du`, where a file with several links counts once (use `Rc::as_ptr`).
4. **`pwd`** is computed by walking up the `Weak` parents, not stored.
5. **No leaks:**
   - count live `Dir` values with a thread-local counter, incremented on creation and decremented in `Drop`;
   - a test shows that removing a directory frees it at once;
   - a test shows that dropping the `Fs` frees every directory.
6. **The shell:**
   - commands are closures in a `HashMap<&str, (usage, Box<dyn Fn(&mut Fs, &[&str]) -> Result<String, String>>)>`, with `help` listing the usages;
   - it reads lines from stdin, and prints a prompt only when stdin is a terminal;
   - errors go to stderr as `vfs: CMD: message`;
   - it exits with 1 if any command failed.
7. **Tests:**
   - unit tests for paths and `..`, hard links, the `mv` cycle check, freeing and a `try_borrow_mut` conflict;
   - integration tests of a full session and of every error message.

## Example

```console
$ cargo run -q <<'EOF'
mkdir -p /home/ada/docs
cd /home/ada
write docs/notes.txt remember the milk
ln docs/notes.txt todo
write todo remember the eggs
cat docs/notes.txt
stat todo
stat docs
tree
mv /home/ada /home/ada/docs
rm docs
pwd
du /
frob
EOF
remember the eggs
file, 17 bytes, 2 link(s), read 1 time(s)
directory /home/ada/docs, 1 entries, 1 strong / 0 weak reference(s)
/
  home/
    ada/
      docs/
        notes.txt (17 bytes)
      todo (17 bytes)
vfs: mv: /home/ada: cannot move a directory into itself
vfs: rm: docs: directory not empty
/home/ada
17 bytes
vfs: frob: unknown command (try help)
```

`du /` reports 17 bytes, not 34: `notes.txt` and `todo` are the same file.

## How to test

```sh
cd solution
cargo test
cargo clippy --all-targets -- -D warnings
cargo build && valgrind --leak-check=full target/debug/vfs < some-script.txt
```

## Questions

1. After the session above, `stat /home` reports "1 strong / 1 weak reference(s)". Where do the strong and the weak references come from? What does it report after `cd /home`, and after `rm -r /home/ada`?
2. Remove the `mv` cycle check and run `mkdir -p /a/b`, then `mv /a /a/b`. What happens to `/a`, and what does `live_dirs()` report after the `Fs` is dropped?
3. `resolve` does `let next = dir.borrow().entries.get(*part).cloned();` and then matches on `next`. What goes wrong if it matches on `dir.borrow().entries.get(*part)` directly and assigns `dir = d` inside the arm?
4. Why can `File` use `Cell` for `reads` but not for `content`?
5. What would change to make `Fs` shareable between threads? Which types become which?

## Stretch goals

- Symbolic links: `Node::Symlink(String)`, followed by `resolve` with a limit on how many links it follows.
- `cp -r`, a deep copy: the opposite of `ln`. Hard links inside the copied tree should stay linked to each other.
- An `undo` command that keeps the removed `Node`s in a stack. They stay alive, because the stack holds an `Rc`.
- A thread-safe version with `Arc<RwLock<Dir>>`, and two threads that create files in the same directory.
