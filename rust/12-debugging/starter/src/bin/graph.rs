//! graph FILE: for each task, the earliest time it can finish if every
//! task runs as soon as its dependencies are done. Lines: "name cost: deps".
use std::cell::RefCell;
use std::collections::HashMap;
use std::rc::Rc;

struct Task {
    name: String,
    cost: u32,
    deps: Vec<Rc<RefCell<Task>>>,
    finish: Option<u32>, // memoized result
}

type TaskRef = Rc<RefCell<Task>>;

fn parse(text: &str) -> Vec<TaskRef> {
    let mut by_name: HashMap<String, TaskRef> = HashMap::new();
    let mut order = Vec::new();
    let lines: Vec<(String, u32, Vec<String>)> = text
        .lines()
        .filter(|l| !l.trim().is_empty() && !l.starts_with('#'))
        .map(|l| {
            let (head, deps) = l.split_once(':').unwrap();
            let (name, cost) = head.split_once(' ').unwrap();
            let deps = deps.split_whitespace().map(String::from).collect();
            (name.to_string(), cost.trim().parse().unwrap(), deps)
        })
        .collect();
    for (name, cost, _) in &lines {
        let task = Rc::new(RefCell::new(Task {
            name: name.clone(),
            cost: *cost,
            deps: vec![],
            finish: None,
        }));
        by_name.insert(name.clone(), Rc::clone(&task));
        order.push(task);
    }
    for (name, _, deps) in &lines {
        let task = &by_name[name];
        for d in deps {
            task.borrow_mut().deps.push(Rc::clone(&by_name[d]));
        }
    }
    order
}

fn finish_time(task: &TaskRef) -> u32 {
    let mut t = task.borrow_mut();
    if let Some(done) = t.finish {
        return done;
    }
    let start = t.deps.iter().map(finish_time).max().unwrap_or(0);
    let done = start + t.cost;
    t.finish = Some(done);
    done
}

fn main() {
    let path = std::env::args().nth(1).expect("usage: graph FILE");
    let tasks = parse(&std::fs::read_to_string(path).unwrap());
    for task in &tasks {
        let done = finish_time(task);
        println!("{:<8} {done:>3}", task.borrow().name);
    }
}
