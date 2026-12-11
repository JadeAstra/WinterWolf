// Data structures as classes: a stack, a queue from two stacks, a linked list, a binary search tree, a min-heap.
class Stack { #items = []; push(x) { this.#items.push(x); return this; } pop() { return this.#items.pop(); } peek() { return this.#items.at(-1); } get size() { return this.#items.length; } }
class Queue { #in = new Stack(); #out = new Stack(); enqueue(x) { this.#in.push(x); } dequeue() { if (!this.#out.size) while (this.#in.size) this.#out.push(this.#in.pop()); return this.#out.pop(); } get size() { return this.#in.size + this.#out.size; } }
const q = new Queue(); [1, 2, 3].forEach(x => q.enqueue(x)); const first = q.dequeue(); q.enqueue(4);
console.log(first, q.dequeue(), q.dequeue(), q.dequeue(), q.dequeue(), q.size);
class Node { constructor(value, next = null) { this.value = value; this.next = next; } }
class LinkedList {
  head = null; length = 0;
  static of(...xs) { const l = new LinkedList(); for (const x of xs.reverse()) l.prepend(x); return l; }
  prepend(x) { this.head = new Node(x, this.head); this.length++; return this; }
  reverse() { let prev = null, cur = this.head; while (cur) { [cur.next, prev, cur] = [prev, cur, cur.next]; } this.head = prev; return this; }
  *[Symbol.iterator]() { for (let n = this.head; n; n = n.next) yield n.value; }
  toString() { return [...this].join(" -> ") || "(empty)"; }
}
const list = LinkedList.of(1, 2, 3, 4);
console.log(String(list), String(list.reverse()), list.length, String(new LinkedList()));
class BST {
  #root = null;
  insert(k) { const node = { k, l: null, r: null }; if (!this.#root) { this.#root = node; return this; } let n = this.#root; for (;;) { const side = k < n.k ? "l" : "r"; if (!n[side]) { n[side] = node; return this; } n = n[side]; } }
  *inorder(n = this.#root) { if (!n) return; yield* this.inorder(n.l); yield n.k; yield* this.inorder(n.r); }
  height(n = this.#root) { return n ? 1 + Math.max(this.height(n.l), this.height(n.r)) : 0; }
  has(k) { let n = this.#root; while (n) { if (k === n.k) return true; n = k < n.k ? n.l : n.r; } return false; }
}
const t = new BST(); [50, 30, 70, 20, 40, 60, 80, 35].forEach(k => t.insert(k));
console.log([...t.inorder()], t.height(), t.has(35), t.has(36));
class MinHeap {
  #a = [];
  push(x) { const a = this.#a; a.push(x); let i = a.length - 1; while (i > 0) { const p = (i - 1) >> 1; if (a[p] <= a[i]) break; [a[p], a[i]] = [a[i], a[p]]; i = p; } }
  pop() { const a = this.#a, top = a[0], last = a.pop(); if (a.length) { a[0] = last; let i = 0; for (;;) { let m = i; for (const c of [2 * i + 1, 2 * i + 2]) if (c < a.length && a[c] < a[m]) m = c; if (m === i) break; [a[m], a[i]] = [a[i], a[m]]; i = m; } } return top; }
  get size() { return this.#a.length; }
}
const h = new MinHeap(); [5, 3, 8, 1, 9, 2].forEach(x => h.push(x));
const drained = []; while (h.size) drained.push(h.pop());
console.log(drained, new Stack().push(1).push(2).peek());
