//! Parsing one request line.

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Command {
    Sub(String),
    Unsub(String),
    Pub(String, String),
    Topics,
    Ping,
    Stats,
    Quit,
}

/// Topic names: 1 to 64 characters from `[A-Za-z0-9._-]`.
fn topic(name: Option<&str>) -> Result<String, String> {
    let name = name.ok_or("missing topic")?;
    let valid = (1..=64).contains(&name.len())
        && name
            .bytes()
            .all(|b| b.is_ascii_alphanumeric() || matches!(b, b'.' | b'_' | b'-'));
    if valid {
        Ok(name.to_string())
    } else {
        Err(format!("invalid topic {name:?}"))
    }
}

pub fn parse(line: &str) -> Result<Command, String> {
    let line = line.trim_end_matches('\r'); // tolerate CRLF clients (telnet)
    let (word, rest) = line.split_once(' ').unwrap_or((line, ""));
    let mut args = rest.split_whitespace();
    let command = match word.to_ascii_uppercase().as_str() {
        "SUB" => Command::Sub(topic(args.next())?),
        "UNSUB" => Command::Unsub(topic(args.next())?),
        "PUB" => {
            let (name, message) = rest.split_once(' ').unwrap_or((rest, ""));
            let name = topic(Some(name).filter(|n| !n.is_empty()))?;
            if message.is_empty() {
                return Err("missing message".into());
            }
            return Ok(Command::Pub(name, message.to_string()));
        }
        "TOPICS" => Command::Topics,
        "PING" => Command::Ping,
        "STATS" => Command::Stats,
        "QUIT" => Command::Quit,
        "" => return Err("empty line".into()),
        other => return Err(format!("unknown command {other}")),
    };
    match args.next() {
        Some(extra) => Err(format!("unexpected argument {extra:?}")),
        None => Ok(command),
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn parses_commands() {
        assert_eq!(parse("SUB news"), Ok(Command::Sub("news".into())));
        assert_eq!(parse("sub news\r"), Ok(Command::Sub("news".into())));
        assert_eq!(
            parse("PUB news  two  spaces kept"),
            Ok(Command::Pub("news".into(), " two  spaces kept".into()))
        );
        assert_eq!(parse("PING"), Ok(Command::Ping));
    }

    #[test]
    fn rejects_bad_lines() {
        assert_eq!(parse(""), Err("empty line".into()));
        assert_eq!(parse("SUB"), Err("missing topic".into()));
        assert_eq!(parse("SUB a/b"), Err("invalid topic \"a/b\"".into()));
        assert_eq!(parse("PUB news"), Err("missing message".into()));
        assert_eq!(parse("PING now"), Err("unexpected argument \"now\"".into()));
        assert_eq!(parse("GET / HTTP/1.1"), Err("unknown command GET".into()));
    }
}
