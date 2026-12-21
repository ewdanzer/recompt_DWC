// What stays in this browser between visits: the ROM, the save and the game's recompiled code. Nothing else has a copy.
const NAME = "dwc", STORE = "files";

function open() {
  return new Promise((resolve, reject) => {
    const request = indexedDB.open(NAME, 1);
    request.onupgradeneeded = () => request.result.createObjectStore(STORE);
    request.onsuccess = () => resolve(request.result);
    request.onerror = () => reject(request.error);
    request.onblocked = () => reject(new Error("the browser's storage is blocked"));
  });
}

async function run(mode, action) {
  const db = await open();
  try {
    return await new Promise((resolve, reject) => {
      const transaction = db.transaction(STORE, mode);
      const request = action(transaction.objectStore(STORE));
      transaction.oncomplete = () => resolve(request.result);
      transaction.onerror = transaction.onabort = () => reject(transaction.error ?? new Error("storage failed"));
    });
  } finally {
    db.close();
  }
}

// These reject if the browser keeps nothing (a private window, a full disk).
export const read = (key) => run("readonly", (store) => store.get(key));
export const write = (key, value) => run("readwrite", (store) => store.put(value, key));
export const remove = (key) => run("readwrite", (store) => store.delete(key));

// Writes the newest value given, one write at a time: a game saves in dozens of small steps. `onresult` gets the last
// one's error, or null, and the value.
export class LatestWriter {
  #key; #next = null; #busy = false; #onresult;
  constructor(key, onresult) {
    this.#key = key;
    this.#onresult = onresult;
  }
  async put(value) {
    this.#next = value;
    if (this.#busy) return;
    this.#busy = true;
    let error = null, last = null;
    while (this.#next) {
      const value = last = this.#next;
      this.#next = null;
      error = null;
      try {
        await write(this.#key, value);
      } catch (e) {
        error = e;
      }
    }
    this.#busy = false;
    this.#onresult(error, last);
  }
}
