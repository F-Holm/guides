//! An in-memory file system, to practice the smart pointers:
//!
//! - directories are `Rc<RefCell<Dir>>`: shared (the tree and the current
//!   directory both point to them) and mutable through shared pointers;
//! - each directory points to its parent with a `Weak`, so parent and child
//!   do not keep each other alive;
//! - files are `Rc<File>`: a hard link is one more `Rc` to the same file, so
//!   the link count is `Rc::strong_count`;
//! - `File` uses `RefCell` for its content and `Cell` for a counter.

pub mod shell;

use std::cell::{Cell, RefCell};
use std::collections::BTreeMap;
use std::fmt::Write;
use std::rc::{Rc, Weak};

pub type DirRef = Rc<RefCell<Dir>>;

pub struct Dir {
    name: String,
    parent: Weak<RefCell<Dir>>,
    entries: BTreeMap<String, Node>,
}

pub struct File {
    content: RefCell<String>,
    reads: Cell<u64>,
}

/// An entry of a directory. Cloning a Node clones the `Rc`: one more pointer
/// to the same directory or file, not a copy of it.
#[derive(Clone)]
pub enum Node {
    Dir(DirRef),
    File(Rc<File>),
}

thread_local! {
    /// How many `Dir` values exist on this thread: tests use it to prove
    /// that dropping the tree frees every directory (no Rc cycles).
    static LIVE_DIRS: Cell<usize> = const { Cell::new(0) };
}

/// The number of directories currently alive on this thread.
pub fn live_dirs() -> usize {
    LIVE_DIRS.with(Cell::get)
}

impl Dir {
    fn new(name: &str, parent: Weak<RefCell<Dir>>) -> DirRef {
        LIVE_DIRS.with(|n| n.set(n.get() + 1));
        Rc::new(RefCell::new(Dir {
            name: name.to_string(),
            parent,
            entries: BTreeMap::new(),
        }))
    }
}

impl Drop for Dir {
    fn drop(&mut self) {
        LIVE_DIRS.with(|n| n.set(n.get() - 1));
    }
}

impl File {
    fn new(text: &str) -> Rc<File> {
        Rc::new(File {
            content: RefCell::new(text.to_string()),
            reads: Cell::new(0),
        })
    }
}

/// The file system: a root, and a current directory. `cwd` is a second `Rc`
/// to a directory that the tree also owns.
pub struct Fs {
    root: DirRef,
    cwd: DirRef,
}

impl Default for Fs {
    fn default() -> Self {
        Self::new()
    }
}

/// Splits "a/b/c" into ("a/b", "c"), and "/c" into ("/", "c").
fn split_last(path: &str) -> Result<(&str, &str), String> {
    let path = path.trim_end_matches('/');
    let (dir, name) = match path.rsplit_once('/') {
        Some(("", name)) => ("/", name),
        Some((dir, name)) => (dir, name),
        None => (".", path),
    };
    if name.is_empty() || name == "." || name == ".." {
        return Err(format!("{path}: invalid name"));
    }
    Ok((dir, name))
}

impl Fs {
    pub fn new() -> Fs {
        let root = Dir::new("", Weak::new());
        Fs {
            cwd: Rc::clone(&root),
            root,
        }
    }

    /// Follows a path from the root (`/a/b`) or from the current directory.
    pub fn resolve(&self, path: &str) -> Result<Node, String> {
        let mut dir = if path.starts_with('/') {
            Rc::clone(&self.root)
        } else {
            Rc::clone(&self.cwd)
        };
        let parts: Vec<&str> = path
            .split('/')
            .filter(|p| !p.is_empty() && *p != ".")
            .collect();
        for (i, part) in parts.iter().enumerate() {
            if *part == ".." {
                // upgrade() turns the Weak into an Rc, if the parent still exists.
                let parent = dir.borrow().parent.upgrade();
                if let Some(parent) = parent {
                    dir = parent;
                }
                continue;
            }
            let next = dir.borrow().entries.get(*part).cloned();
            match next {
                Some(Node::Dir(d)) => dir = d,
                Some(Node::File(f)) if i == parts.len() - 1 => return Ok(Node::File(f)),
                Some(Node::File(_)) => return Err(format!("{path}: not a directory")),
                None => return Err(format!("{path}: no such file or directory")),
            }
        }
        Ok(Node::Dir(dir))
    }

    fn resolve_dir(&self, path: &str) -> Result<DirRef, String> {
        match self.resolve(path)? {
            Node::Dir(d) => Ok(d),
            Node::File(_) => Err(format!("{path}: not a directory")),
        }
    }

    fn resolve_file(&self, path: &str) -> Result<Rc<File>, String> {
        match self.resolve(path)? {
            Node::File(f) => Ok(f),
            Node::Dir(_) => Err(format!("{path}: is a directory")),
        }
    }

    /// Adds `node` as `name` in `dir`. Fails if the name is taken.
    fn insert(dir: &DirRef, name: &str, node: Node) -> Result<(), String> {
        let mut d = dir.borrow_mut();
        if d.entries.contains_key(name) {
            return Err(format!("{name}: already exists"));
        }
        if let Node::Dir(child) = &node {
            let mut c = child.borrow_mut();
            c.parent = Rc::downgrade(dir); // a Weak: the child does not own its parent
            c.name = name.to_string();
        }
        d.entries.insert(name.to_string(), node);
        Ok(())
    }

    pub fn mkdir(&mut self, path: &str, parents: bool) -> Result<(), String> {
        if parents {
            let mut dir = if path.starts_with('/') {
                Rc::clone(&self.root)
            } else {
                Rc::clone(&self.cwd)
            };
            for part in path.split('/').filter(|p| !p.is_empty()) {
                let existing = dir.borrow().entries.get(part).cloned();
                dir = match existing {
                    Some(Node::Dir(d)) => d,
                    Some(Node::File(_)) => return Err(format!("{part}: not a directory")),
                    None => {
                        let d = Dir::new(part, Weak::new());
                        Fs::insert(&dir, part, Node::Dir(Rc::clone(&d)))?;
                        d
                    }
                };
            }
            return Ok(());
        }
        let (parent, name) = split_last(path)?;
        let parent = self.resolve_dir(parent)?;
        Fs::insert(&parent, name, Node::Dir(Dir::new(name, Weak::new())))
    }

    /// Creates the file, or replaces its content. Every hard link sees the
    /// change: they are the same `File`.
    pub fn write(&mut self, path: &str, text: &str) -> Result<(), String> {
        match self.resolve(path) {
            Ok(Node::File(f)) => {
                *f.content.borrow_mut() = text.to_string();
                Ok(())
            }
            Ok(Node::Dir(_)) => Err(format!("{path}: is a directory")),
            Err(_) => {
                let (parent, name) = split_last(path)?;
                Fs::insert(
                    &self.resolve_dir(parent)?,
                    name,
                    Node::File(File::new(text)),
                )
            }
        }
    }

    pub fn cat(&self, path: &str) -> Result<String, String> {
        let f = self.resolve_file(path)?;
        f.reads.set(f.reads.get() + 1); // Cell: change a Copy value through &
        let text = f.content.borrow().clone();
        Ok(text)
    }

    /// A hard link: a second name for the same file (one more `Rc`).
    pub fn ln(&mut self, target: &str, link: &str) -> Result<(), String> {
        let file = self.resolve_file(target)?;
        let (parent, name) = split_last(link)?;
        Fs::insert(&self.resolve_dir(parent)?, name, Node::File(file))
    }

    pub fn rm(&mut self, path: &str, recursive: bool) -> Result<(), String> {
        let (parent, name) = split_last(path)?;
        let parent = self.resolve_dir(parent)?;
        let node = parent
            .borrow()
            .entries
            .get(name)
            .cloned()
            .ok_or(format!("{path}: no such file or directory"))?;
        if let Node::Dir(d) = &node {
            if !recursive && !d.borrow().entries.is_empty() {
                return Err(format!("{path}: directory not empty"));
            }
            if self.is_ancestor_or_self(d, &self.cwd) {
                return Err(format!("{path}: contains the current directory"));
            }
        }
        parent.borrow_mut().entries.remove(name);
        Ok(())
        // `node` is dropped here: the last Rc to a removed directory frees
        // it, and with it every directory below it.
    }

    /// Whether `a` is `b` or one of `b`'s ancestors.
    fn is_ancestor_or_self(&self, a: &DirRef, b: &DirRef) -> bool {
        let mut cur = Some(Rc::clone(b));
        while let Some(d) = cur {
            if Rc::ptr_eq(&d, a) {
                return true;
            }
            cur = d.borrow().parent.upgrade();
        }
        false
    }

    /// Moves or renames. Moving a directory into itself or below itself is
    /// refused: the tree would have a cycle of `Rc`s that is never freed.
    pub fn mv(&mut self, from: &str, to: &str) -> Result<(), String> {
        let (from_parent, from_name) = split_last(from)?;
        let from_parent = self.resolve_dir(from_parent)?;
        let node = from_parent
            .borrow()
            .entries
            .get(from_name)
            .cloned()
            .ok_or(format!("{from}: no such file or directory"))?;
        // `to` may be an existing directory (move into it) or a new name.
        let (dest, name) = match self.resolve(to) {
            Ok(Node::Dir(d)) => (d, from_name.to_string()),
            Ok(Node::File(_)) => return Err(format!("{to}: already exists")),
            Err(_) => {
                let (p, n) = split_last(to)?;
                (self.resolve_dir(p)?, n.to_string())
            }
        };
        if let Node::Dir(d) = &node
            && self.is_ancestor_or_self(d, &dest)
        {
            return Err(format!("{from}: cannot move a directory into itself"));
        }
        if dest.borrow().entries.contains_key(&name) {
            return Err(format!("{name}: already exists"));
        }
        from_parent.borrow_mut().entries.remove(from_name);
        Fs::insert(&dest, &name, node)
    }

    pub fn cd(&mut self, path: &str) -> Result<(), String> {
        self.cwd = self.resolve_dir(path)?; // the old cwd's Rc is dropped
        Ok(())
    }

    /// The path of a directory, found by walking up the `Weak` parents.
    pub fn path_of(dir: &DirRef) -> String {
        let mut names = Vec::new();
        let mut cur = Some(Rc::clone(dir));
        while let Some(d) = cur {
            let d = d.borrow();
            if !d.name.is_empty() {
                names.push(d.name.clone());
            }
            cur = d.parent.upgrade();
        }
        names.reverse();
        format!("/{}", names.join("/"))
    }

    pub fn pwd(&self) -> String {
        Fs::path_of(&self.cwd)
    }

    pub fn ls(&self, path: &str) -> Result<Vec<String>, String> {
        match self.resolve(path)? {
            Node::Dir(d) => Ok(d
                .borrow()
                .entries
                .iter()
                .map(|(name, node)| match node {
                    Node::Dir(_) => format!("{name}/"),
                    Node::File(_) => name.clone(),
                })
                .collect()),
            Node::File(_) => Ok(vec![path.to_string()]),
        }
    }

    pub fn stat(&self, path: &str) -> Result<String, String> {
        Ok(match self.resolve(path)? {
            Node::File(f) => format!(
                "file, {} bytes, {} link(s), read {} time(s)",
                f.content.borrow().len(),
                // The tree's Rcs, plus the one `f` holds right now.
                Rc::strong_count(&f) - 1,
                f.reads.get()
            ),
            Node::Dir(d) => format!(
                "directory {}, {} entries, {} strong / {} weak reference(s)",
                Fs::path_of(&d),
                d.borrow().entries.len(),
                Rc::strong_count(&d) - 1,
                Rc::weak_count(&d)
            ),
        })
    }

    pub fn tree(&self) -> String {
        fn walk(dir: &DirRef, depth: usize, out: &mut String) {
            for (name, node) in &dir.borrow().entries {
                match node {
                    Node::Dir(d) => {
                        let _ = writeln!(out, "{}{name}/", "  ".repeat(depth));
                        walk(d, depth + 1, out);
                    }
                    Node::File(f) => {
                        let _ = writeln!(
                            out,
                            "{}{name} ({} bytes)",
                            "  ".repeat(depth),
                            f.content.borrow().len()
                        );
                    }
                }
            }
        }
        let mut out = String::from("/\n");
        walk(&self.root, 1, &mut out);
        out
    }

    /// Total bytes below a directory. A file with several links counts once.
    pub fn du(&self, path: &str) -> Result<usize, String> {
        fn walk(node: &Node, seen: &mut Vec<*const File>) -> usize {
            match node {
                Node::File(f) => {
                    let p = Rc::as_ptr(f);
                    if seen.contains(&p) {
                        return 0;
                    }
                    seen.push(p);
                    f.content.borrow().len()
                }
                Node::Dir(d) => d.borrow().entries.values().map(|n| walk(n, seen)).sum(),
            }
        }
        Ok(walk(&self.resolve(path)?, &mut Vec::new()))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn paths_and_parents() {
        let mut fs = Fs::new();
        fs.mkdir("/a/b/c", true).unwrap();
        fs.cd("/a/b/c").unwrap();
        assert_eq!(fs.pwd(), "/a/b/c");
        fs.cd("../..").unwrap();
        assert_eq!(fs.pwd(), "/a");
        fs.cd("..").unwrap();
        fs.cd("..").unwrap(); // the root's parent is the root
        assert_eq!(fs.pwd(), "/");
    }

    #[test]
    fn hard_links_share_one_file() {
        let mut fs = Fs::new();
        fs.write("/notes", "v1").unwrap();
        fs.ln("/notes", "/copy").unwrap();
        fs.write("/copy", "v2").unwrap();
        assert_eq!(fs.cat("/notes").unwrap(), "v2");
        assert_eq!(
            fs.stat("/notes").unwrap(),
            "file, 2 bytes, 2 link(s), read 1 time(s)"
        );
        fs.rm("/notes", false).unwrap();
        assert_eq!(
            fs.stat("/copy").unwrap(),
            "file, 2 bytes, 1 link(s), read 1 time(s)"
        );
        assert_eq!(fs.du("/").unwrap(), 2);
    }

    #[test]
    fn moving_into_itself_is_refused() {
        let mut fs = Fs::new();
        fs.mkdir("/a/b", true).unwrap();
        assert_eq!(
            fs.mv("/a", "/a/b"),
            Err("/a: cannot move a directory into itself".into())
        );
        fs.mv("/a/b", "/b2").unwrap();
        assert_eq!(fs.ls("/").unwrap(), ["a/", "b2/"]);
        let b2 = fs.resolve_dir("/b2").unwrap();
        assert_eq!(Fs::path_of(&b2), "/b2"); // the Weak parent was updated
    }

    #[test]
    fn dropping_the_tree_frees_every_directory() {
        let before = live_dirs();
        {
            let mut fs = Fs::new();
            fs.mkdir("/x/y/z", true).unwrap();
            fs.cd("/x/y").unwrap();
            assert_eq!(live_dirs(), before + 4);
            fs.rm("/x/y/z", false).unwrap();
            assert_eq!(live_dirs(), before + 3); // freed as soon as it was removed
        }
        assert_eq!(live_dirs(), before); // parents are Weak: no cycles, no leaks
    }

    #[test]
    fn refcell_rules_are_checked_at_run_time() {
        let fs = Fs::new();
        let root = Rc::clone(&fs.root);
        let reading = root.borrow();
        assert!(root.try_borrow_mut().is_err()); // borrow_mut() would panic here
        drop(reading);
        assert!(root.try_borrow_mut().is_ok());
    }
}
