//! The rules of the chat: who is in which room, and who receives each line.
//!
//! A plain state machine. Input goes in through the methods, and output
//! accumulates in a queue that the caller empties with [`Hub::next_output`].
//! There are no sockets, tasks or locks here, so the tests are simple calls.

use std::collections::{BTreeMap, HashMap, VecDeque};
use std::sync::Arc;

/// Identifies a connection. Never reused, unlike names.
pub type Id = u64;

pub const LOBBY: &str = "#lobby";
pub const MAX_MESSAGE: usize = 1000;

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
#[must_use]
pub enum Action {
    Keep,
    /// End this session, after delivering its pending lines.
    Quit,
}

struct Member {
    name: Arc<str>,
    room: String,
}

#[derive(Default)]
pub struct Hub {
    members: HashMap<Id, Member>,
    names: HashMap<Arc<str>, Id>,
    /// Sorted, so that /rooms and /who have a fixed order. A room exists
    /// while it has members.
    rooms: BTreeMap<String, BTreeMap<Arc<str>, Id>>,
    output: VecDeque<(Id, Arc<str>)>,
}

pub fn valid_room(room: &str) -> bool {
    room.strip_prefix('#').is_some_and(|name| {
        (1..=32).contains(&name.len())
            && name
                .bytes()
                .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b == b'-')
    })
}

/// Names come from certificates, but they must also work in `/msg NAME`.
pub fn valid_name(name: &str) -> bool {
    (1..=32).contains(&name.len())
        && name.starts_with(|c: char| c.is_ascii_lowercase())
        && name
            .bytes()
            .all(|b| b.is_ascii_lowercase() || b.is_ascii_digit() || b"_-".contains(&b))
}

impl Hub {
    /// The next line to send, and to whom.
    pub fn next_output(&mut self) -> Option<(Id, Arc<str>)> {
        self.output.pop_front()
    }

    pub fn users(&self) -> usize {
        self.members.len()
    }

    /// Adds a user to the lobby. `false` if the name is already connected.
    pub fn login(&mut self, id: Id, name: &str) -> bool {
        if self.names.contains_key(name) {
            return false;
        }
        let name: Arc<str> = name.into();
        self.names.insert(Arc::clone(&name), id);
        // Announced before joining: the newcomer gets a welcome instead.
        self.say_to_room(LOBBY, format!("* {name} joined {LOBBY}"));
        self.tell(id, format!("* welcome, {name}; you are in {LOBBY}"));
        self.rooms
            .entry(LOBBY.into())
            .or_default()
            .insert(Arc::clone(&name), id);
        self.members.insert(
            id,
            Member {
                name,
                room: LOBBY.into(),
            },
        );
        true
    }

    /// Does nothing if the user has already left.
    pub fn logout(&mut self, id: Id) {
        if let Some(member) = self.members.remove(&id) {
            self.names.remove(&member.name);
            self.leave(&member.name, &member.room);
        }
    }

    /// A line for everyone.
    pub fn announce(&mut self, line: &str) {
        let line: Arc<str> = line.into();
        self.output
            .extend(self.members.keys().map(|&id| (id, Arc::clone(&line))));
    }

    /// Executes a line from a user.
    pub fn handle(&mut self, id: Id, line: &str) -> Action {
        let Some(me) = self.members.get(&id) else {
            return Action::Quit;
        };
        let (name, room) = (Arc::clone(&me.name), me.room.clone());
        if line.is_empty() {
            return Action::Keep;
        }
        if line.chars().count() > MAX_MESSAGE {
            self.tell(
                id,
                format!("! message too long ({MAX_MESSAGE} characters at most)"),
            );
            return Action::Keep;
        }
        // A terminal obeys escape sequences in what it prints. No user may
        // send those to another.
        let line = line.replace(char::is_control, "\u{fffd}");
        if !line.starts_with('/') {
            self.say_to_room(&room, format!("<{name}> {line}"));
            return Action::Keep;
        }
        let (command, args) = split(&line);
        match command {
            "/quit" => {
                self.tell(id, "* bye".into());
                return Action::Quit;
            }
            "/join" => self.join(id, &name, &room, args),
            "/who" => {
                let names: Vec<&str> = self.rooms[&room].keys().map(|n| &**n).collect();
                self.tell(id, format!("* in {room}: {}", names.join(" ")));
            }
            "/rooms" => {
                let rooms: Vec<String> = self
                    .rooms
                    .iter()
                    .map(|(r, m)| format!("{r}({})", m.len()))
                    .collect();
                self.tell(id, format!("* rooms: {}", rooms.join(" ")));
            }
            "/msg" => self.private(id, &name, args),
            _ => self.tell(
                id,
                format!("! unknown command {command} (try /join /who /rooms /msg /quit)"),
            ),
        }
        Action::Keep
    }

    fn join(&mut self, id: Id, name: &Arc<str>, old: &str, new: &str) {
        if !valid_room(new) {
            return self.tell(
                id,
                "! usage: /join #room (lowercase letters, digits, '-')".into(),
            );
        }
        if new == old {
            return self.tell(id, format!("! you are already in {new}"));
        }
        self.leave(name, old);
        self.rooms
            .entry(new.into())
            .or_default()
            .insert(Arc::clone(name), id);
        self.members.get_mut(&id).expect("handle checked it").room = new.into();
        self.say_to_room(new, format!("* {name} joined {new}"));
    }

    fn private(&mut self, id: Id, name: &str, args: &str) {
        let (to, text) = split(args);
        if to.is_empty() || text.is_empty() {
            return self.tell(id, "! usage: /msg user text".into());
        }
        let Some(&target) = self.names.get(to) else {
            return self.tell(id, format!("! no such user: {to}"));
        };
        self.tell(target, format!("[private] <{name}> {text}"));
        if target != id {
            self.tell(id, format!("[private to {to}] {text}"));
        }
    }

    fn leave(&mut self, name: &str, room: &str) {
        let Some(members) = self.rooms.get_mut(room) else {
            return;
        };
        members.remove(name);
        if members.is_empty() {
            self.rooms.remove(room);
        } else {
            self.say_to_room(room, format!("* {name} left {room}"));
        }
    }

    fn tell(&mut self, id: Id, line: String) {
        self.output.push_back((id, line.into()));
    }

    fn say_to_room(&mut self, room: &str, line: String) {
        // One allocation, however many members there are.
        let line: Arc<str> = line.into();
        if let Some(members) = self.rooms.get(room) {
            self.output
                .extend(members.values().map(|&id| (id, Arc::clone(&line))));
        }
    }
}

/// `"/msg bob hi there"` is `("/msg", "bob hi there")`.
fn split(s: &str) -> (&str, &str) {
    s.split_once(' ').map_or((s, ""), |(first, rest)| {
        (first, rest.trim_start_matches(' '))
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    /// Logs in the users, with ids 1, 2, 3..., and discards the output.
    fn hub(names: &[&str]) -> Hub {
        let mut hub = Hub::default();
        for (id, name) in (1..).zip(names) {
            assert!(hub.login(id, name));
        }
        output(&mut hub);
        hub
    }

    fn output(hub: &mut Hub) -> Vec<String> {
        std::iter::from_fn(|| hub.next_output())
            .map(|(id, line)| format!("{id}: {line}"))
            .collect()
    }

    /// Handles a line, and returns everything that it caused.
    fn say(hub: &mut Hub, id: Id, line: &str) -> Vec<String> {
        assert_eq!(hub.handle(id, line), Action::Keep);
        output(hub)
    }

    #[test]
    fn login_and_logout() {
        let mut h = hub(&["alice"]);
        assert!(h.login(2, "bob"));
        assert_eq!(
            output(&mut h),
            [
                "1: * bob joined #lobby",
                "2: * welcome, bob; you are in #lobby"
            ]
        );
        assert!(!h.login(3, "bob"), "already connected");
        h.logout(3); // the refused one must not remove the original
        assert_eq!((h.users(), output(&mut h).len()), (2, 0));
        h.logout(2);
        assert_eq!(output(&mut h), ["1: * bob left #lobby"]);
        assert!(h.login(4, "bob"), "the name is free again");
    }

    #[test]
    fn lines_go_to_the_room() {
        let mut h = hub(&["alice", "bob", "carol"]);
        assert_eq!(
            say(&mut h, 3, "/join #dev"),
            [
                "1: * carol left #lobby",
                "2: * carol left #lobby",
                "3: * carol joined #dev"
            ]
        );
        assert_eq!(say(&mut h, 1, "hi"), ["1: <alice> hi", "2: <alice> hi"]);
        assert_eq!(say(&mut h, 3, "echo"), ["3: <carol> echo"]);
        assert_eq!(say(&mut h, 1, "/who"), ["1: * in #lobby: alice bob"]);
        assert_eq!(say(&mut h, 1, "/rooms"), ["1: * rooms: #dev(1) #lobby(2)"]);
        say(&mut h, 3, "/join #lobby");
        assert_eq!(
            say(&mut h, 1, "/rooms"),
            ["1: * rooms: #lobby(3)"],
            "empty rooms disappear"
        );
    }

    #[test]
    fn private_messages() {
        let mut h = hub(&["alice", "bob"]);
        assert_eq!(
            say(&mut h, 1, "/msg bob  psst you"),
            [
                "2: [private] <alice> psst you",
                "1: [private to bob] psst you"
            ]
        );
        assert_eq!(
            say(&mut h, 1, "/msg alice note"),
            ["1: [private] <alice> note"]
        );
        assert_eq!(say(&mut h, 1, "/msg dave hi"), ["1: ! no such user: dave"]);
        assert_eq!(say(&mut h, 1, "/msg bob"), ["1: ! usage: /msg user text"]);
    }

    #[test]
    fn refused_lines() {
        let mut h = hub(&["alice", "bob"]);
        assert_eq!(say(&mut h, 1, ""), [""; 0]);
        assert_eq!(
            say(&mut h, 1, "/join lobby"),
            ["1: ! usage: /join #room (lowercase letters, digits, '-')"]
        );
        assert_eq!(
            say(&mut h, 1, "/join #lobby"),
            ["1: ! you are already in #lobby"]
        );
        assert_eq!(
            say(&mut h, 1, "/dance"),
            ["1: ! unknown command /dance (try /join /who /rooms /msg /quit)"]
        );
        assert_eq!(
            say(&mut h, 1, &"ñ".repeat(1001)),
            ["1: ! message too long (1000 characters at most)"]
        );
        assert_eq!(
            say(&mut h, 1, &"ñ".repeat(1000)).len(),
            2,
            "characters, not bytes"
        );
    }

    #[test]
    fn control_characters_are_replaced() {
        let mut h = hub(&["alice"]);
        assert_eq!(say(&mut h, 1, "\x1b[2Jboo"), ["1: <alice> \u{fffd}[2Jboo"]);
    }

    #[test]
    fn quitting() {
        let mut h = hub(&["alice", "bob"]);
        assert_eq!(h.handle(1, "/quit"), Action::Quit);
        assert_eq!(output(&mut h), ["1: * bye"]);
        h.logout(1);
        assert_eq!(output(&mut h), ["2: * alice left #lobby"]);
        // A line that was already on its way when the user left.
        assert_eq!(h.handle(1, "late"), Action::Quit);
        assert_eq!(output(&mut h), [""; 0]);
    }

    #[test]
    fn names_and_rooms() {
        for ok in ["a", "bob", "x_1-y"] {
            assert!(valid_name(ok), "{ok}");
        }
        for bad in ["", "Bob", "1a", "a b", "ñ", &"a".repeat(33)] {
            assert!(!valid_name(bad), "{bad}");
        }
        assert!(valid_room("#a-1") && valid_room(&format!("#{}", "a".repeat(32))));
        for bad in ["", "#", "a", "#A", "#a b", &format!("#{}", "a".repeat(33))] {
            assert!(!valid_room(bad), "{bad}");
        }
    }
}
