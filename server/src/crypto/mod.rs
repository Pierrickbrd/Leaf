//! What keeps a library unreadable from outside Leaf.
//!
//! Nothing here knows what a library is. `container` seals and opens one file, block by block,
//! so that a page of a volume is read without opening the volume; `keys` makes the keys that
//! seal it and the envelopes that keep those keys. The rest of the server meets them through
//! `Read + Seek` and `Write`, which is all it asked of a `File`.

pub mod container;
pub mod keys;
pub mod keysfile;
pub mod objects;
pub mod vault;
