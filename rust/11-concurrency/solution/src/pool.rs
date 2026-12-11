//! A fixed-size thread pool built from the standard library only.
//!
//! Jobs go through one `mpsc` channel. The receiving end cannot be cloned,
//! so the workers share it behind `Arc<Mutex<..>>`: whichever worker takes
//! the lock first gets the next job.

use std::any::Any;
use std::panic::{self, AssertUnwindSafe};
use std::sync::atomic::{AtomicUsize, Ordering};
use std::sync::{Arc, Mutex, mpsc};
use std::thread::{self, JoinHandle};

/// A job: any closure that can be sent to another thread and run once.
type Job = Box<dyn FnOnce() + Send + 'static>;

pub struct ThreadPool {
    sender: Option<mpsc::Sender<Job>>,
    workers: Vec<JoinHandle<()>>,
    panics: Arc<AtomicUsize>,
}

/// The result of a submitted job, available once the job has run.
pub struct Handle<T> {
    receiver: mpsc::Receiver<thread::Result<T>>,
}

impl<T> Handle<T> {
    /// Waits for the job. `Err` holds the panic payload if the job panicked.
    pub fn join(self) -> Result<T, Box<dyn Any + Send>> {
        self.receiver
            .recv()
            .expect("the pool dropped a job without running it")
    }
}

impl ThreadPool {
    /// Starts `size` worker threads. Panics if `size` is 0.
    pub fn new(size: usize) -> ThreadPool {
        assert!(size > 0, "a pool needs at least one thread");
        let (sender, receiver) = mpsc::channel::<Job>();
        let receiver = Arc::new(Mutex::new(receiver));
        let panics = Arc::new(AtomicUsize::new(0));
        let workers = (0..size)
            .map(|id| {
                let receiver = Arc::clone(&receiver);
                let panics = Arc::clone(&panics);
                thread::Builder::new()
                    .name(format!("pool-{id}"))
                    .spawn(move || {
                        loop {
                            // The guard is a temporary: the lock is released at the
                            // end of this statement, before the job runs.
                            let message = receiver.lock().unwrap().recv();
                            let Ok(job) = message else { break }; // channel closed: shut down
                            // A panicking job must not kill the worker.
                            if panic::catch_unwind(AssertUnwindSafe(job)).is_err() {
                                panics.fetch_add(1, Ordering::Relaxed);
                            }
                        }
                    })
                    .expect("spawn a worker thread")
            })
            .collect();
        ThreadPool {
            sender: Some(sender),
            workers,
            panics,
        }
    }

    /// Runs `f` on some worker, and forgets about it.
    pub fn execute(&self, f: impl FnOnce() + Send + 'static) {
        self.sender
            .as_ref()
            .expect("the pool is running")
            .send(Box::new(f))
            .expect("workers are alive");
    }

    /// Runs `f` on some worker and returns a handle to its result.
    pub fn submit<T: Send + 'static>(&self, f: impl FnOnce() -> T + Send + 'static) -> Handle<T> {
        let (tx, rx) = mpsc::sync_channel(1);
        self.execute(move || {
            let result = panic::catch_unwind(AssertUnwindSafe(f));
            let failed = result.is_err();
            let _ = tx.send(result); // the caller may have dropped the handle
            if failed {
                // Re-raise so that the worker counts it as well.
                panic::resume_unwind(Box::new("job panicked"));
            }
        });
        Handle { receiver: rx }
    }

    /// How many jobs have panicked so far.
    pub fn panicked_jobs(&self) -> usize {
        self.panics.load(Ordering::Relaxed)
    }

    pub fn size(&self) -> usize {
        self.workers.len()
    }
}

impl Drop for ThreadPool {
    /// Graceful shutdown: close the channel, so that each worker's `recv`
    /// fails once the queued jobs are done, and wait for them all.
    fn drop(&mut self) {
        drop(self.sender.take());
        for worker in self.workers.drain(..) {
            let _ = worker.join();
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::time::Duration;

    #[test]
    fn runs_every_job_before_shutting_down() {
        let counter = Arc::new(AtomicUsize::new(0));
        {
            let pool = ThreadPool::new(4);
            for _ in 0..100 {
                let counter = Arc::clone(&counter);
                pool.execute(move || {
                    thread::sleep(Duration::from_micros(100));
                    counter.fetch_add(1, Ordering::Relaxed);
                });
            }
        } // Drop waits for all of them
        assert_eq!(counter.load(Ordering::Relaxed), 100);
    }

    #[test]
    fn submit_returns_results_and_survives_panics() {
        let pool = ThreadPool::new(2);
        let handles: Vec<Handle<u64>> = (0..10u64)
            .map(|i| {
                pool.submit(move || {
                    if i == 3 {
                        panic!("job {i} failed");
                    }
                    i * i
                })
            })
            .collect();
        let results: Vec<Result<u64, String>> = handles
            .into_iter()
            .map(|h| {
                h.join()
                    .map_err(|e| e.downcast_ref::<String>().cloned().unwrap_or_default())
            })
            .collect();
        assert_eq!(results[2], Ok(4));
        assert_eq!(results[3], Err("job 3 failed".to_string()));
        assert_eq!(results[9], Ok(81));
        assert_eq!(pool.panicked_jobs(), 1);
        // Both workers are still alive.
        assert_eq!(pool.submit(|| 7).join().unwrap(), 7);
    }

    #[test]
    fn jobs_run_on_the_named_workers() {
        let pool = ThreadPool::new(3);
        let name = pool
            .submit(|| thread::current().name().map(String::from))
            .join()
            .unwrap();
        assert!(name.unwrap().starts_with("pool-"));
    }
}
