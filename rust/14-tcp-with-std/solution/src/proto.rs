//! The wire format. TCP delivers a stream of bytes, not messages: the
//! protocol has to say where each message ends. Here every frame is
//!
//! ```text
//! +--------+----------------+-----------------+
//! | tag u8 | length u32 BE  | payload (length) |
//! +--------+----------------+-----------------+
//! ```

use std::io::{self, Read, Write};

/// The largest payload accepted. Checked *before* allocating: otherwise a
/// client could send a length of 4 GiB and make the server try to allocate it.
pub const MAX_PAYLOAD: u32 = 1 << 20;

#[derive(Debug, Clone, PartialEq, Eq)]
pub enum Frame {
    // Requests
    Put(Vec<u8>),
    Get(u64),
    List,
    // Responses
    Created(u64),
    Data(Vec<u8>),
    Ids(Vec<u64>),
    Error(String),
}

mod tag {
    pub const PUT: u8 = 0x01;
    pub const GET: u8 = 0x02;
    pub const LIST: u8 = 0x03;
    pub const CREATED: u8 = 0x81;
    pub const DATA: u8 = 0x82;
    pub const IDS: u8 = 0x83;
    pub const ERROR: u8 = 0xff;
}

fn invalid(msg: impl Into<String>) -> io::Error {
    io::Error::new(io::ErrorKind::InvalidData, msg.into())
}

/// Writes one frame. Call `flush()` on a buffered writer to send it.
pub fn write_frame(w: &mut impl Write, frame: &Frame) -> io::Result<()> {
    let ids_bytes;
    let (t, payload): (u8, &[u8]) = match frame {
        Frame::Put(data) => (tag::PUT, data),
        Frame::Get(id) => {
            ids_bytes = id.to_be_bytes().to_vec();
            (tag::GET, &ids_bytes)
        }
        Frame::List => (tag::LIST, &[]),
        Frame::Created(id) => {
            ids_bytes = id.to_be_bytes().to_vec();
            (tag::CREATED, &ids_bytes)
        }
        Frame::Data(data) => (tag::DATA, data),
        Frame::Ids(ids) => {
            ids_bytes = ids.iter().flat_map(|id| id.to_be_bytes()).collect();
            (tag::IDS, &ids_bytes)
        }
        Frame::Error(msg) => (tag::ERROR, msg.as_bytes()),
    };
    let len = u32::try_from(payload.len())
        .ok()
        .filter(|&n| n <= MAX_PAYLOAD)
        .ok_or_else(|| {
            io::Error::new(
                io::ErrorKind::InvalidInput,
                format!("payload of {} bytes is too large", payload.len()),
            )
        })?;
    w.write_all(&[t])?;
    w.write_all(&len.to_be_bytes())?;
    w.write_all(payload)
}

/// Reads one frame. `Ok(None)` means the peer closed the connection cleanly,
/// between frames; closing in the middle of a frame is `UnexpectedEof`.
///
/// `read_exact` matters: a single `read` may return fewer bytes than asked
/// for, however small the frame (see the `one_byte_at_a_time` test).
pub fn read_frame(r: &mut impl Read) -> io::Result<Option<Frame>> {
    let mut t = [0u8; 1];
    match r.read_exact(&mut t) {
        Ok(()) => {}
        Err(e) if e.kind() == io::ErrorKind::UnexpectedEof => return Ok(None),
        Err(e) => return Err(e),
    }
    // Check the tag first: a client speaking another protocol (say, HTTP's
    // "GET /") is then reported as such, not as an absurd length.
    if ![
        tag::PUT,
        tag::GET,
        tag::LIST,
        tag::CREATED,
        tag::DATA,
        tag::IDS,
        tag::ERROR,
    ]
    .contains(&t[0])
    {
        return Err(invalid(format!("unknown frame tag {:#04x}", t[0])));
    }
    let mut len = [0u8; 4];
    r.read_exact(&mut len)?;
    let len = u32::from_be_bytes(len);
    if len > MAX_PAYLOAD {
        return Err(invalid(format!(
            "frame of {len} bytes exceeds the limit of {MAX_PAYLOAD}"
        )));
    }
    let mut payload = vec![0u8; len as usize];
    r.read_exact(&mut payload)?;

    let id = |p: &[u8]| -> io::Result<u64> {
        let bytes: [u8; 8] = p
            .try_into()
            .map_err(|_| invalid(format!("expected 8 bytes, got {}", p.len())))?;
        Ok(u64::from_be_bytes(bytes))
    };
    let frame = match t[0] {
        tag::PUT => Frame::Put(payload),
        tag::GET => Frame::Get(id(&payload)?),
        tag::LIST if payload.is_empty() => Frame::List,
        tag::CREATED => Frame::Created(id(&payload)?),
        tag::DATA => Frame::Data(payload),
        tag::IDS if payload.len() % 8 == 0 => {
            Frame::Ids(payload.chunks_exact(8).map(|c| id(c).unwrap()).collect())
        }
        tag::ERROR => Frame::Error(String::from_utf8_lossy(&payload).into_owned()),
        other => {
            return Err(invalid(format!(
                "bad payload for frame tag {other:#04x}: {len} bytes"
            )));
        }
    };
    Ok(Some(frame))
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::io::Cursor;

    fn round_trip(frame: Frame) {
        let mut buf = Vec::new();
        write_frame(&mut buf, &frame).unwrap();
        assert_eq!(read_frame(&mut Cursor::new(&buf)).unwrap(), Some(frame));
    }

    #[test]
    fn every_frame_round_trips() {
        for f in [
            Frame::Put(b"hello".to_vec()),
            Frame::Get(42),
            Frame::List,
            Frame::Created(u64::MAX),
            Frame::Data(vec![]),
            Frame::Ids(vec![1, 2, 300]),
            Frame::Error("no such paste".into()),
        ] {
            round_trip(f);
        }
    }

    #[test]
    fn exact_bytes_on_the_wire() {
        let mut buf = Vec::new();
        write_frame(&mut buf, &Frame::Get(258)).unwrap();
        assert_eq!(buf, [0x02, 0, 0, 0, 8, 0, 0, 0, 0, 0, 0, 1, 2]);
    }

    /// A reader that returns one byte per call, as a slow network might.
    struct Trickle<'a>(&'a [u8]);

    impl Read for Trickle<'_> {
        fn read(&mut self, buf: &mut [u8]) -> io::Result<usize> {
            if self.0.is_empty() || buf.is_empty() {
                return Ok(0);
            }
            buf[0] = self.0[0];
            self.0 = &self.0[1..];
            Ok(1)
        }
    }

    #[test]
    fn one_byte_at_a_time() {
        let mut buf = Vec::new();
        write_frame(&mut buf, &Frame::Put(b"split anywhere".to_vec())).unwrap();
        write_frame(&mut buf, &Frame::List).unwrap();
        let mut r = Trickle(&buf);
        assert_eq!(
            read_frame(&mut r).unwrap(),
            Some(Frame::Put(b"split anywhere".to_vec()))
        );
        assert_eq!(read_frame(&mut r).unwrap(), Some(Frame::List));
        assert_eq!(read_frame(&mut r).unwrap(), None); // clean end
    }

    #[test]
    fn truncated_and_invalid_frames() {
        let err = read_frame(&mut Cursor::new([0x01, 0, 0, 0, 5, b'a'])).unwrap_err();
        assert_eq!(err.kind(), io::ErrorKind::UnexpectedEof);
        let err = read_frame(&mut Cursor::new([0x01, 0xff, 0xff, 0xff, 0xff])).unwrap_err();
        assert_eq!(
            err.to_string(),
            "frame of 4294967295 bytes exceeds the limit of 1048576"
        );
        let err = read_frame(&mut Cursor::new([0x47, 0x45, 0x54, 0x20, 0x2f])).unwrap_err(); // "GET /"
        assert_eq!(err.to_string(), "unknown frame tag 0x47");
        let err = read_frame(&mut Cursor::new([0x03, 0, 0, 0, 1, 7])).unwrap_err(); // LIST takes no payload
        assert_eq!(err.to_string(), "bad payload for frame tag 0x03: 1 bytes");
        let err = read_frame(&mut Cursor::new([0x02, 0, 0, 0, 1, 7])).unwrap_err();
        assert_eq!(err.to_string(), "expected 8 bytes, got 1");
    }

    #[test]
    fn refuses_to_write_huge_frames() {
        let err = write_frame(
            &mut Vec::new(),
            &Frame::Put(vec![0; MAX_PAYLOAD as usize + 1]),
        )
        .unwrap_err();
        assert_eq!(err.kind(), io::ErrorKind::InvalidInput);
    }
}
