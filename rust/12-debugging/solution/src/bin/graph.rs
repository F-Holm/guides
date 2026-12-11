//! graph FILE: for each task, the earliest time it can finish if every
//! task runs as soon as its dependencies are done. Lines: "name cost: deps".
//! A dependency cycle is reported (exit status 1).
use std::cell::RefCell;
use std::collections::HashMap;
use std::process::ExitCode;
use std::rc::Rc;

#[derive(Clone, Copy)]
enum State {
    New,
    Visiting, // on the current path: meeting it again means a cycle
    Done(u32),
}

struct Task {
    name: String,
    cost: u32,
    deps: Vec<Rc<RefCell<Task>>>,
    state: State,
}

type TaskRef = Rc<RefCell<Task>>;

fn parse(text: &str) -> Result<Vec<TaskRef>, String> {
    let mut by_name: HashMap<String, TaskRef> = HashMap::new();
    let mut order = Vec::new();
    let mut lines = Vec::new();
    for (n, l) in text.lines().enumerate() {
        if l.trim().is_empty() || l.trim_start().starts_with('#') {
            continue;
        }
        let bad = || format!("line {}: expected \"name cost: deps\"", n + 1);
        let (head, deps) = l.split_once(':').ok_or_else(bad)?;
        let (name, cost) = head.trim().split_once(' ').ok_or_else(bad)?;
        let cost: u32 = cost.trim().parse().map_err(|_| bad())?;
        let deps: Vec<String> = deps.split_whitespace().map(String::from).collect();
        lines.push((name.to_string(), cost, deps));
    }
    for (name, cost, _) in &lines {
        let task = Rc::new(RefCell::new(Task {
            name: name.clone(),
            cost: *cost,
            deps: vec![],
            state: State::New,
        }));
        by_name.insert(name.clone(), Rc::clone(&task));
        order.push(task);
    }
    for (name, _, deps) in &lines {
        for d in deps {
            let dep = by_name
                .get(d)
                .ok_or_else(|| format!("{name}: unknown dependency {d:?}"))?;
            by_name[name].borrow_mut().deps.push(Rc::clone(dep));
        }
    }
    Ok(order)
}

fn finish_time(task: &TaskRef, path: &mut Vec<String>) -> Result<u32, String> {
    // Read what we need and end the borrow before recursing: the recursion
    // may come back to this task (a cycle), and must find it unborrowed.
    let (deps, cost) = {
        let mut t = task.borrow_mut();
        match t.state {
            State::Done(done) => return Ok(done),
            State::Visiting => {
                let start = path
                    .iter()
                    .position(|n| *n == t.name)
                    .expect("a visiting task is on the path");
                let mut cycle = path[start..].to_vec();
                cycle.push(t.name.clone());
                return Err(format!("dependency cycle: {}", cycle.join(" -> ")));
            }
            State::New => t.state = State::Visiting,
        }
        path.push(t.name.clone());
        (t.deps.clone(), t.cost)
    };
    let mut start = 0;
    for dep in &deps {
        start = start.max(finish_time(dep, path)?);
    }
    path.pop();
    let done = start + cost;
    task.borrow_mut().state = State::Done(done);
    Ok(done)
}

fn run(path: &str) -> Result<(), String> {
    let text = std::fs::read_to_string(path).map_err(|e| format!("{path}: {e}"))?;
    let tasks = parse(&text)?;
    let mut lines = Vec::new();
    for task in &tasks {
        let done = finish_time(task, &mut Vec::new())?;
        lines.push(format!("{:<8} {done:>3}", task.borrow().name));
    }
    for l in lines {
        println!("{l}");
    }
    Ok(())
}

fn main() -> ExitCode {
    let Some(path) = std::env::args().nth(1) else {
        eprintln!("usage: graph FILE");
        return ExitCode::from(2);
    };
    match run(&path) {
        Ok(()) => ExitCode::SUCCESS,
        Err(e) => {
            eprintln!("graph: {e}");
            ExitCode::FAILURE
        }
    }
}
