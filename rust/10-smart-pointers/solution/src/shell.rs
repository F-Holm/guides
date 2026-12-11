//! A command interpreter for [`Fs`]. Each command is a closure stored in a
//! `Box<dyn Fn>`: closures all have different types, and boxing them as
//! trait objects lets one `HashMap` hold them all.

use std::collections::HashMap;

use crate::Fs;

type Command = Box<dyn Fn(&mut Fs, &[&str]) -> Result<String, String>>;

pub struct Shell {
    pub fs: Fs,
    commands: HashMap<&'static str, (&'static str, Command)>,
}

fn one<'a>(args: &[&'a str], usage: &str) -> Result<&'a str, String> {
    match args {
        [a] => Ok(a),
        _ => Err(format!("usage: {usage}")),
    }
}

impl Default for Shell {
    fn default() -> Self {
        Self::new()
    }
}

impl Shell {
    pub fn new() -> Shell {
        let mut shell = Shell {
            fs: Fs::new(),
            commands: HashMap::new(),
        };
        shell.add("mkdir", "mkdir [-p] DIR", |fs, args| match args {
            ["-p", dir] => fs.mkdir(dir, true).map(|_| String::new()),
            [dir] => fs.mkdir(dir, false).map(|_| String::new()),
            _ => Err("usage: mkdir [-p] DIR".into()),
        });
        shell.add("write", "write FILE TEXT...", |fs, args| match args {
            [file, text @ ..] => fs.write(file, &text.join(" ")).map(|_| String::new()),
            [] => Err("usage: write FILE TEXT...".into()),
        });
        shell.add("cat", "cat FILE", |fs, args| fs.cat(one(args, "cat FILE")?));
        shell.add("ln", "ln TARGET LINK", |fs, args| match args {
            [target, link] => fs.ln(target, link).map(|_| String::new()),
            _ => Err("usage: ln TARGET LINK".into()),
        });
        shell.add("rm", "rm [-r] PATH", |fs, args| match args {
            ["-r", path] => fs.rm(path, true).map(|_| String::new()),
            [path] => fs.rm(path, false).map(|_| String::new()),
            _ => Err("usage: rm [-r] PATH".into()),
        });
        shell.add("mv", "mv FROM TO", |fs, args| match args {
            [from, to] => fs.mv(from, to).map(|_| String::new()),
            _ => Err("usage: mv FROM TO".into()),
        });
        shell.add("cd", "cd DIR", |fs, args| {
            fs.cd(args.first().copied().unwrap_or("/"))
                .map(|_| String::new())
        });
        shell.add("pwd", "pwd", |fs, _| Ok(fs.pwd()));
        shell.add("ls", "ls [PATH]", |fs, args| {
            Ok(fs.ls(args.first().copied().unwrap_or("."))?.join("  "))
        });
        shell.add("stat", "stat PATH", |fs, args| {
            fs.stat(one(args, "stat PATH")?)
        });
        shell.add("tree", "tree", |fs, _| Ok(fs.tree().trim_end().to_string()));
        shell.add("du", "du [PATH]", |fs, args| {
            Ok(format!(
                "{} bytes",
                fs.du(args.first().copied().unwrap_or("."))?
            ))
        });
        shell
    }

    /// Registers a command. `impl Fn(...) + 'static`: any closure that does
    /// not borrow anything local, boxed into the table.
    fn add(
        &mut self,
        name: &'static str,
        usage: &'static str,
        f: impl Fn(&mut Fs, &[&str]) -> Result<String, String> + 'static,
    ) {
        self.commands.insert(name, (usage, Box::new(f)));
    }

    /// Runs one line. Returns its output (possibly empty), or an error.
    pub fn run(&mut self, line: &str) -> Result<String, String> {
        let words: Vec<&str> = line.split_whitespace().collect();
        let Some((name, args)) = words.split_first() else {
            return Ok(String::new());
        };
        if *name == "help" {
            let mut usages: Vec<&str> = self.commands.values().map(|(usage, _)| *usage).collect();
            usages.sort();
            return Ok(usages.join("\n"));
        }
        let (_, command) = self
            .commands
            .get(name)
            .ok_or(format!("{name}: unknown command (try help)"))?;
        command(&mut self.fs, args).map_err(|e| format!("{name}: {e}"))
    }
}
