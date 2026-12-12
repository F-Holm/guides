//! A blocking client: one request, one response.

use std::io::{self, BufReader, BufWriter, Write};
use std::net::{TcpStream, ToSocketAddrs};
use std::time::Duration;

use crate::proto::{Frame, read_frame, write_frame};

pub struct Client {
    reader: BufReader<TcpStream>,
    writer: BufWriter<TcpStream>,
}

impl Client {
    /// Connects, trying each address the name resolves to (IPv6 and IPv4),
    /// with a timeout on each attempt and on every response.
    pub fn connect(addr: impl ToSocketAddrs, timeout: Duration) -> io::Result<Client> {
        let mut last_error = io::Error::new(
            io::ErrorKind::InvalidInput,
            "the address resolved to nothing",
        );
        for a in addr.to_socket_addrs()? {
            match TcpStream::connect_timeout(&a, timeout) {
                Ok(stream) => {
                    stream.set_read_timeout(Some(timeout))?;
                    return Ok(Client {
                        reader: BufReader::new(stream.try_clone()?),
                        writer: BufWriter::new(stream),
                    });
                }
                Err(e) => last_error = e,
            }
        }
        Err(last_error)
    }

    /// Sends a request and waits for its response. An `Error` frame from the
    /// server becomes an `io::Error`.
    pub fn call(&mut self, request: &Frame) -> io::Result<Frame> {
        write_frame(&mut self.writer, request)?;
        self.writer.flush()?;
        match read_frame(&mut self.reader)? {
            Some(Frame::Error(msg)) => Err(io::Error::other(msg)),
            Some(frame) => Ok(frame),
            None => Err(io::Error::new(
                io::ErrorKind::UnexpectedEof,
                "the server closed the connection",
            )),
        }
    }

    pub fn put(&mut self, data: &[u8]) -> io::Result<u64> {
        match self.call(&Frame::Put(data.to_vec()))? {
            Frame::Created(id) => Ok(id),
            other => Err(unexpected(&other)),
        }
    }

    pub fn get(&mut self, id: u64) -> io::Result<Vec<u8>> {
        match self.call(&Frame::Get(id))? {
            Frame::Data(data) => Ok(data),
            other => Err(unexpected(&other)),
        }
    }

    pub fn list(&mut self) -> io::Result<Vec<u64>> {
        match self.call(&Frame::List)? {
            Frame::Ids(ids) => Ok(ids),
            other => Err(unexpected(&other)),
        }
    }
}

fn unexpected(frame: &Frame) -> io::Error {
    io::Error::new(
        io::ErrorKind::InvalidData,
        format!("unexpected response: {frame:?}"),
    )
}
