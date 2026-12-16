// The code shown beside the bars, in each language, written the way that
// language's own guide asks: Microsoft's C# conventions, PEP 8, rustfmt and
// the Rust API guidelines, and for TypeScript and JavaScript, which have no
// single official guide, the TypeScript handbook's and MDN's style as
// Prettier lays it out.
//
// A recorded step names a moment of its algorithm by a number (see the
// recorders in backend.cpp); each listing says which of its lines is that
// moment, so the highlight follows in any language.
#include "backend.h"

namespace {

// JavaScript is the TypeScript without its types: another signature, and now
// and then a declaration that no longer spells out its type.
Listing untyped(const Listing &ts, const QString &signature, const QHash<int, QString> &replaced = {}) {
    Listing js = ts;
    js.lines[0] = signature;
    for (auto it = replaced.begin(); it != replaced.end(); ++it)
        js.lines[it.key()] = it.value();
    return js;
}

// Work from right to left so the smallest remaining value settles first.
// Moments: 0 the start, 4 a comparison, 5 a swap.
Listing bubble(int language) {
    const Listing ts{{"function bubbleSort(a: number[]): void {",
                      "  for (let i = 0; i < a.length - 1; i++) {",
                      "    for (let j = a.length - 1; j > i; j--) {",
                      "      if (a[j - 1] > a[j]) {",
                      "        [a[j - 1], a[j]] = [a[j], a[j - 1]];",
                      "      }",
                      "    }",
                      "  }",
                      "}"},
                     {{0, 0}, {4, 3}, {5, 4}}};
    switch (language) {
    case Backend::CSharp:
        return {{"static void BubbleSort(Span<int> a)",
                 "{",
                 "    for (var i = 0; i < a.Length - 1; i++)",
                 "    {",
                 "        for (var j = a.Length - 1; j > i; j--)",
                 "        {",
                 "            if (a[j - 1] > a[j])",
                 "            {",
                 "                (a[j - 1], a[j]) = (a[j], a[j - 1]);",
                 "            }",
                 "        }",
                 "    }",
                 "}"},
                {{0, 0}, {4, 6}, {5, 8}}};
    case Backend::Python:
        return {{"def bubble_sort(a: list[int]) -> None:",
                 "    for i in range(len(a) - 1):",
                 "        for j in range(len(a) - 1, i, -1):",
                 "            if a[j - 1] > a[j]:",
                 "                a[j - 1], a[j] = a[j], a[j - 1]"},
                {{0, 0}, {4, 3}, {5, 4}}};
    case Backend::Rust:
        return {{"fn bubble_sort(a: &mut [i32]) {",
                 "    for i in 0..a.len().saturating_sub(1) {",
                 "        for j in (i + 1..a.len()).rev() {",
                 "            if a[j - 1] > a[j] {",
                 "                a.swap(j - 1, j);",
                 "            }",
                 "        }",
                 "    }",
                 "}"},
                {{0, 0}, {4, 3}, {5, 4}}};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function bubbleSort(a) {");
    }
    return {};
}

// Find the smallest remaining value and place it at the front on each pass.
// Moments: 0 the start, 2 a new pass, 4 a comparison, 5 a new smallest,
// 6 the swap, 7 the swap check when the minimum is already in place.
Listing selection(int language) {
    const QHash<int, int> at{{0, 0}, {2, 2}, {4, 4}, {5, 5}, {6, 9}, {7, 8}};
    const Listing ts{{"function selectionSort(a: number[]): void {",
                      "  for (let i = 0; i < a.length - 1; i++) {",
                      "    let low = i;",
                      "    for (let j = i + 1; j < a.length; j++) {",
                      "      if (a[j] < a[low]) {",
                      "        low = j;",
                      "      }",
                      "    }",
                      "    if (low !== i) {",
                      "      [a[i], a[low]] = [a[low], a[i]];",
                      "    }",
                      "  }",
                      "}"},
                     at};
    switch (language) {
    case Backend::CSharp:
        return {{"static void SelectionSort(Span<int> a)",
                 "{",
                 "    for (var i = 0; i < a.Length - 1; i++)",
                 "    {",
                 "        var low = i;",
                 "        for (var j = i + 1; j < a.Length; j++)",
                 "        {",
                 "            if (a[j] < a[low])",
                 "            {",
                 "                low = j;",
                 "            }",
                 "        }",
                 "        if (low != i)",
                 "        {",
                 "            (a[i], a[low]) = (a[low], a[i]);",
                 "        }",
                 "    }",
                 "}"},
                {{0, 0}, {2, 4}, {4, 7}, {5, 9}, {6, 14}, {7, 12}}};
    case Backend::Python:
        return {{"def selection_sort(a: list[int]) -> None:",
                 "    for i in range(len(a) - 1):",
                 "        low = i",
                 "        for j in range(i + 1, len(a)):",
                 "            if a[j] < a[low]:",
                 "                low = j",
                 "        if low != i:",
                 "            a[i], a[low] = a[low], a[i]"},
                {{0, 0}, {2, 2}, {4, 4}, {5, 5}, {6, 7}, {7, 6}}};
    case Backend::Rust:
        return {{"fn selection_sort(a: &mut [i32]) {",
                 "    for i in 0..a.len().saturating_sub(1) {",
                 "        let mut low = i;",
                 "        for j in i + 1..a.len() {",
                 "            if a[j] < a[low] {",
                 "                low = j;",
                 "            }",
                 "        }",
                 "        if low != i {",
                 "            a.swap(i, low);",
                 "        }",
                 "    }",
                 "}"},
                at};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function selectionSort(a) {");
    }
    return {};
}

// Moments: 0 the start, 2 taking the key, 4 a comparison, 5 a shift, 7 placing the key.
Listing insertion(int language) {
    const QHash<int, int> at{{0, 0}, {2, 2}, {4, 4}, {5, 5}, {7, 8}};
    const Listing ts{{"function insertionSort(a: number[]): void {",
                      "  for (let i = 1; i < a.length; i++) {",
                      "    const key = a[i];",
                      "    let j = i - 1;",
                      "    while (j >= 0 && a[j] > key) {",
                      "      a[j + 1] = a[j];",
                      "      j--;",
                      "    }",
                      "    a[j + 1] = key;",
                      "  }",
                      "}"},
                     at};
    switch (language) {
    case Backend::CSharp:
        return {{"static void InsertionSort(Span<int> a)",
                 "{",
                 "    for (var i = 1; i < a.Length; i++)",
                 "    {",
                 "        var key = a[i];",
                 "        var j = i - 1;",
                 "        while (j >= 0 && a[j] > key)",
                 "        {",
                 "            a[j + 1] = a[j];",
                 "            j--;",
                 "        }",
                 "        a[j + 1] = key;",
                 "    }",
                 "}"},
                {{0, 0}, {2, 4}, {4, 6}, {5, 8}, {7, 11}}};
    case Backend::Python:
        return {{"def insertion_sort(a: list[int]) -> None:",
                 "    for i in range(1, len(a)):",
                 "        key = a[i]",
                 "        j = i - 1",
                 "        while j >= 0 and a[j] > key:",
                 "            a[j + 1] = a[j]",
                 "            j -= 1",
                 "        a[j + 1] = key"},
                {{0, 0}, {2, 2}, {4, 4}, {5, 5}, {7, 7}}};
    case Backend::Rust:
        // An index is a usize, which can't go below zero, so j is the gap
        // itself here rather than the position to its left.
        return {{"fn insertion_sort(a: &mut [i32]) {",
                 "    for i in 1..a.len() {",
                 "        let key = a[i];",
                 "        let mut j = i;",
                 "        while j > 0 && a[j - 1] > key {",
                 "            a[j] = a[j - 1];",
                 "            j -= 1;",
                 "        }",
                 "        a[j] = key;",
                 "    }",
                 "}"},
                at};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function insertionSort(a) {");
    }
    return {};
}

// Moments: 0 the start, 3 splitting a range, 9 a comparison, 14 writing back.
// C# and Rust hand each half on as a slice of its own; the others pass the
// range's two ends.
Listing merge(int language) {
    const Listing ts{{"function mergeSort(a: number[], lo: number, hi: number): void {",
                      "  if (hi - lo < 2) return;",
                      "  const mid = Math.floor((lo + hi) / 2);",
                      "  mergeSort(a, lo, mid);",
                      "  mergeSort(a, mid, hi);",
                      "  const merged: number[] = [];",
                      "  let i = lo;",
                      "  let j = mid;",
                      "  while (i < mid && j < hi) {",
                      "    merged.push(a[i] <= a[j] ? a[i++] : a[j++]);",
                      "  }",
                      "  merged.push(...a.slice(i, mid), ...a.slice(j, hi));",
                      "  a.splice(lo, merged.length, ...merged);",
                      "}"},
                     {{0, 0}, {3, 2}, {9, 9}, {14, 12}}};
    switch (language) {
    case Backend::CSharp:
        return {{"static void MergeSort(Span<int> a)",
                 "{",
                 "    if (a.Length < 2)",
                 "    {",
                 "        return;",
                 "    }",
                 "    var mid = a.Length / 2;",
                 "    MergeSort(a[..mid]);",
                 "    MergeSort(a[mid..]);",
                 "    var merged = new int[a.Length];",
                 "    var (i, j, k) = (0, mid, 0);",
                 "    while (i < mid && j < a.Length)",
                 "    {",
                 "        merged[k++] = a[i] <= a[j] ? a[i++] : a[j++];",
                 "    }",
                 "    a[i..mid].CopyTo(merged.AsSpan(k));",
                 "    a[j..].CopyTo(merged.AsSpan(k + mid - i));",
                 "    merged.CopyTo(a);",
                 "}"},
                {{0, 0}, {3, 6}, {9, 13}, {14, 17}}};
    case Backend::Python:
        return {{"def merge_sort(a: list[int], lo: int, hi: int) -> None:",
                 "    if hi - lo < 2:",
                 "        return",
                 "    mid = (lo + hi) // 2",
                 "    merge_sort(a, lo, mid)",
                 "    merge_sort(a, mid, hi)",
                 "    merged = []",
                 "    i, j = lo, mid",
                 "    while i < mid and j < hi:",
                 "        if a[i] <= a[j]:",
                 "            merged.append(a[i])",
                 "            i += 1",
                 "        else:",
                 "            merged.append(a[j])",
                 "            j += 1",
                 "    a[lo:hi] = merged + a[i:mid] + a[j:hi]"},
                {{0, 0}, {3, 3}, {9, 9}, {14, 15}}};
    case Backend::Rust:
        return {{"fn merge_sort(a: &mut [i32]) {",
                 "    if a.len() < 2 {",
                 "        return;",
                 "    }",
                 "    let mid = a.len() / 2;",
                 "    merge_sort(&mut a[..mid]);",
                 "    merge_sort(&mut a[mid..]);",
                 "    let mut merged = Vec::with_capacity(a.len());",
                 "    let (mut i, mut j) = (0, mid);",
                 "    while i < mid && j < a.len() {",
                 "        if a[i] <= a[j] {",
                 "            merged.push(a[i]);",
                 "            i += 1;",
                 "        } else {",
                 "            merged.push(a[j]);",
                 "            j += 1;",
                 "        }",
                 "    }",
                 "    merged.extend_from_slice(&a[i..mid]);",
                 "    merged.extend_from_slice(&a[j..]);",
                 "    a.copy_from_slice(&merged);",
                 "}"},
                {{0, 0}, {3, 4}, {9, 10}, {14, 20}}};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function mergeSort(a, lo, hi) {", {{5, "  const merged = [];"}});
    }
    return {};
}

// Moments: 0 the start, 3 choosing the pivot, 6 a comparison, 7 a swap,
// 9 placing the pivot.
Listing quick(int language) {
    const Listing ts{{"function quickSort(a: number[], lo: number, hi: number): void {",
                      "  if (lo >= hi) return;",
                      "  const pivot = a[hi];",
                      "  let i = lo;",
                      "  for (let j = lo; j < hi; j++) {",
                      "    if (a[j] < pivot) {",
                      "      [a[i], a[j]] = [a[j], a[i]];",
                      "      i++;",
                      "    }",
                      "  }",
                      "  [a[i], a[hi]] = [a[hi], a[i]];",
                      "  quickSort(a, lo, i - 1);",
                      "  quickSort(a, i + 1, hi);",
                      "}"},
                     {{0, 0}, {3, 2}, {6, 5}, {7, 6}, {9, 10}}};
    switch (language) {
    case Backend::CSharp:
        return {{"static void QuickSort(Span<int> a)",
                 "{",
                 "    if (a.Length < 2)",
                 "    {",
                 "        return;",
                 "    }",
                 "    var pivot = a[^1];",
                 "    var i = 0;",
                 "    for (var j = 0; j < a.Length - 1; j++)",
                 "    {",
                 "        if (a[j] < pivot)",
                 "        {",
                 "            (a[i], a[j]) = (a[j], a[i]);",
                 "            i++;",
                 "        }",
                 "    }",
                 "    (a[i], a[^1]) = (a[^1], a[i]);",
                 "    QuickSort(a[..i]);",
                 "    QuickSort(a[(i + 1)..]);",
                 "}"},
                {{0, 0}, {3, 6}, {6, 10}, {7, 12}, {9, 16}}};
    case Backend::Python:
        return {{"def quick_sort(a: list[int], lo: int, hi: int) -> None:",
                 "    if lo >= hi:",
                 "        return",
                 "    pivot = a[hi]",
                 "    i = lo",
                 "    for j in range(lo, hi):",
                 "        if a[j] < pivot:",
                 "            a[i], a[j] = a[j], a[i]",
                 "            i += 1",
                 "    a[i], a[hi] = a[hi], a[i]",
                 "    quick_sort(a, lo, i - 1)",
                 "    quick_sort(a, i + 1, hi)"},
                {{0, 0}, {3, 3}, {6, 6}, {7, 7}, {9, 9}}};
    case Backend::Rust:
        return {{"fn quick_sort(a: &mut [i32]) {",
                 "    if a.len() < 2 {",
                 "        return;",
                 "    }",
                 "    let hi = a.len() - 1;",
                 "    let pivot = a[hi];",
                 "    let mut i = 0;",
                 "    for j in 0..hi {",
                 "        if a[j] < pivot {",
                 "            a.swap(i, j);",
                 "            i += 1;",
                 "        }",
                 "    }",
                 "    a.swap(i, hi);",
                 "    quick_sort(&mut a[..i]);",
                 "    quick_sort(&mut a[i + 1..]);",
                 "}"},
                {{0, 0}, {3, 5}, {6, 8}, {7, 9}, {9, 13}}};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function quickSort(a, lo, hi) {");
    }
    return {};
}

// Moments: 0 the start, 4 looking at the middle, 5 finding the target,
// 7 going right, 9 going left, 10 giving up. Every language keeps hi one past
// the last candidate, which is the form Rust's unsigned indexes need.
Listing binarySearch(int language) {
    const Listing ts{{"function binarySearch(a: number[], target: number): number {",
                      "  let lo = 0;",
                      "  let hi = a.length;",
                      "  while (lo < hi) {",
                      "    const mid = Math.floor((lo + hi) / 2);",
                      "    if (a[mid] === target) {",
                      "      return mid;",
                      "    }",
                      "    if (a[mid] < target) {",
                      "      lo = mid + 1;",
                      "    } else {",
                      "      hi = mid;",
                      "    }",
                      "  }",
                      "  return -1;",
                      "}"},
                     {{0, 0}, {4, 5}, {5, 6}, {7, 9}, {9, 11}, {10, 14}}};
    switch (language) {
    case Backend::CSharp:
        return {{"static int BinarySearch(ReadOnlySpan<int> a, int target)",
                 "{",
                 "    var (lo, hi) = (0, a.Length);",
                 "    while (lo < hi)",
                 "    {",
                 "        var mid = lo + (hi - lo) / 2;",
                 "        if (a[mid] == target)",
                 "        {",
                 "            return mid;",
                 "        }",
                 "        if (a[mid] < target)",
                 "        {",
                 "            lo = mid + 1;",
                 "        }",
                 "        else",
                 "        {",
                 "            hi = mid;",
                 "        }",
                 "    }",
                 "    return -1;",
                 "}"},
                {{0, 0}, {4, 6}, {5, 8}, {7, 12}, {9, 16}, {10, 19}}};
    case Backend::Python:
        return {{"def binary_search(a: list[int], target: int) -> int:",
                 "    lo, hi = 0, len(a)",
                 "    while lo < hi:",
                 "        mid = (lo + hi) // 2",
                 "        if a[mid] == target:",
                 "            return mid",
                 "        if a[mid] < target:",
                 "            lo = mid + 1",
                 "        else:",
                 "            hi = mid",
                 "    return -1"},
                {{0, 0}, {4, 4}, {5, 5}, {7, 7}, {9, 9}, {10, 10}}};
    case Backend::Rust:
        return {{"use std::cmp::Ordering;",
                 "",
                 "fn binary_search(a: &[i32], target: i32) -> Option<usize> {",
                 "    let (mut lo, mut hi) = (0, a.len());",
                 "    while lo < hi {",
                 "        let mid = lo + (hi - lo) / 2;",
                 "        match a[mid].cmp(&target) {",
                 "            Ordering::Equal => return Some(mid),",
                 "            Ordering::Less => lo = mid + 1,",
                 "            Ordering::Greater => hi = mid,",
                 "        }",
                 "    }",
                 "    None",
                 "}"},
                {{0, 2}, {4, 6}, {5, 7}, {7, 8}, {9, 9}, {10, 12}}};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function binarySearch(a, target) {");
    }
    return {};
}

Listing morris(int language) {
    // Visit through a callback so storing the inorder output is optional.
    const Listing ts{{"function morris(root: TreeNode | null, visit: (value: number) => void): void {",
                      "  let current = root;",
                      "  while (current !== null) {",
                      "    if (current.left === null) {",
                      "      visit(current.value);",
                      "    } else {",
                      "      let predecessor = current.left;",
                      "      while (predecessor.right !== null && predecessor.right !== current) {",
                      "        predecessor = predecessor.right;",
                      "      }",
                      "      if (predecessor.right === null) {",
                      "        predecessor.right = current;",
                      "        current = current.left;",
                      "        continue;",
                      "      }",
                      "      predecessor.right = null;",
                      "      visit(current.value);",
                      "    }",
                      "    current = current.right;",
                      "  }",
                      "}"},
                     {{0, 0}, {1, 4}, {2, 6}, {3, 8}, {4, 11}, {5, 15}, {6, 16}, {7, 18}}};
    switch (language) {
    case Backend::CSharp:
        return {{"static void Morris(Node? root, Action<int> visit)",
                 "{",
                 "    var current = root;",
                 "    while (current is not null)",
                 "    {",
                 "        if (current.Left is null)",
                 "        {",
                 "            visit(current.Value);",
                 "        }",
                 "        else",
                 "        {",
                 "            var predecessor = current.Left;",
                 "            while (predecessor.Right is not null && predecessor.Right != current)",
                 "            {",
                 "                predecessor = predecessor.Right;",
                 "            }",
                 "            if (predecessor.Right is null)",
                 "            {",
                 "                predecessor.Right = current;",
                 "                current = current.Left;",
                 "                continue;",
                 "            }",
                 "            predecessor.Right = null;",
                 "            visit(current.Value);",
                 "        }",
                 "        current = current.Right;",
                 "    }",
                 "}"},
                {{0, 0}, {1, 7}, {2, 11}, {3, 14}, {4, 18}, {5, 22}, {6, 23}, {7, 25}}};
    case Backend::Python:
        return {{"def morris(root, visit):",
                 "    current = root",
                 "    while current is not None:",
                 "        if current.left is None:",
                 "            visit(current.value)",
                 "        else:",
                 "            predecessor = current.left",
                 "            while predecessor.right is not None and predecessor.right is not current:",
                 "                predecessor = predecessor.right",
                 "            if predecessor.right is None:",
                 "                predecessor.right = current",
                 "                current = current.left",
                 "                continue",
                 "            predecessor.right = None",
                 "            visit(current.value)",
                 "        current = current.right"},
                {{0, 0}, {1, 4}, {2, 6}, {3, 8}, {4, 10}, {5, 13}, {6, 14}, {7, 15}}};
    case Backend::Rust:
        return {{"struct Node {",
                 "    value: i32,",
                 "    left: Option<usize>,",
                 "    right: Option<usize>,",
                 "}",
                 "",
                 "fn morris(nodes: &mut [Node], root: Option<usize>, mut visit: impl FnMut(i32)) {",
                 "    let mut current = root;",
                 "    while let Some(index) = current {",
                 "        if let Some(mut predecessor) = nodes[index].left {",
                 "            while let Some(right) = nodes[predecessor].right {",
                 "                if right == index {",
                 "                    break;",
                 "                }",
                 "                predecessor = right;",
                 "            }",
                 "            if nodes[predecessor].right.is_none() {",
                 "                nodes[predecessor].right = current;",
                 "                current = nodes[index].left;",
                 "                continue;",
                 "            }",
                 "            nodes[predecessor].right = None;",
                 "            visit(nodes[index].value);",
                 "        } else {",
                 "            visit(nodes[index].value);",
                 "        }",
                 "        current = nodes[index].right;",
                 "    }",
                 "}"},
                {{0, 6}, {1, 24}, {2, 9}, {3, 14}, {4, 17}, {5, 21}, {6, 22}, {7, 26}}};
    case Backend::TypeScript:
        return ts;
    case Backend::JavaScript:
        return untyped(ts, "function morris(root, visit) {");
    }
    return {};
}

Listing breadthFirst(int language) {
    using B = Backend;
    const Listing ts{{"function bfs(root: TreeNode | null, visit: (value: number) => void): void {",
                      "  if (root === null) return;",
                      "  const queue: TreeNode[] = [root];",
                      "  while (queue.length > 0) {",
                      "    const node = queue.shift()!;",
                      "    visit(node.value);",
                      "    if (node.left !== null) queue.push(node.left);",
                      "    if (node.right !== null) queue.push(node.right);",
                      "  }",
                      "}"},
                     {{B::EnqueueRoot, 2}, {B::DequeueNode, 4}, {B::VisitNode, 5},
                      {B::EnqueueLeft, 6}, {B::EnqueueRight, 7}, {B::TreeWalkDone, 3}}};
    switch (language) {
    case B::Python:
        return {{"from collections import deque",
                 "",
                 "def bfs(root, visit):",
                 "    if root is None:",
                 "        return",
                 "    queue = deque([root])",
                 "    while queue:",
                 "        node = queue.popleft()",
                 "        visit(node.value)",
                 "        if node.left is not None:",
                 "            queue.append(node.left)",
                 "        if node.right is not None:",
                 "            queue.append(node.right)"},
                {{B::EnqueueRoot, 5}, {B::DequeueNode, 7}, {B::VisitNode, 8},
                 {B::EnqueueLeft, 10}, {B::EnqueueRight, 12}, {B::TreeWalkDone, 6}}};
    case B::CSharp:
        return {{"static void Bfs(Node? root, Action<int> visit)",
                 "{",
                 "    if (root is null) return;",
                 "    var queue = new Queue<Node>();",
                 "    queue.Enqueue(root);",
                 "    while (queue.Count > 0)",
                 "    {",
                 "        var node = queue.Dequeue();",
                 "        visit(node.Value);",
                 "        if (node.Left is not null) queue.Enqueue(node.Left);",
                 "        if (node.Right is not null) queue.Enqueue(node.Right);",
                 "    }",
                 "}"},
                {{B::EnqueueRoot, 4}, {B::DequeueNode, 7}, {B::VisitNode, 8},
                 {B::EnqueueLeft, 9}, {B::EnqueueRight, 10}, {B::TreeWalkDone, 5}}};
    case B::TypeScript:
        return ts;
    case B::JavaScript:
        return untyped(ts, "function bfs(root, visit) {",
                       {{2, "  const queue = [root];"}, {4, "    const node = queue.shift();"}});
    case B::Rust:
        return {{"use std::collections::VecDeque;",
                 "",
                 "struct Node {",
                 "    value: i32,",
                 "    left: Option<usize>,",
                 "    right: Option<usize>,",
                 "}",
                 "",
                 "fn bfs(nodes: &[Node], root: Option<usize>, mut visit: impl FnMut(i32)) {",
                 "    let Some(root) = root else { return };",
                 "    let mut queue = VecDeque::from([root]);",
                 "    while let Some(index) = queue.pop_front() {",
                 "        let node = &nodes[index];",
                 "        visit(node.value);",
                 "        if let Some(left) = node.left {",
                 "            queue.push_back(left);",
                 "        }",
                 "        if let Some(right) = node.right {",
                 "            queue.push_back(right);",
                 "        }",
                 "    }",
                 "}"},
                {{B::EnqueueRoot, 10}, {B::DequeueNode, 11}, {B::VisitNode, 13},
                 {B::EnqueueLeft, 15}, {B::EnqueueRight, 18}, {B::TreeWalkDone, 11}}};
    }
    return {};
}

Listing depthFirst(int language) {
    using B = Backend;
    const Listing ts{{"function dfs(root: TreeNode | null, visit: (value: number) => void): void {",
                      "  if (root === null) return;",
                      "  const stack: TreeNode[] = [root];",
                      "  while (stack.length > 0) {",
                      "    const node = stack.pop()!;",
                      "    visit(node.value);",
                      "    if (node.right !== null) stack.push(node.right);",
                      "    if (node.left !== null) stack.push(node.left);",
                      "  }",
                      "}"},
                     {{B::PushRoot, 2}, {B::PopNode, 4}, {B::VisitNode, 5},
                      {B::PushRight, 6}, {B::PushLeft, 7}, {B::TreeWalkDone, 3}}};
    switch (language) {
    case B::Python:
        return {{"def dfs(root, visit):",
                 "    if root is None:",
                 "        return",
                 "    stack = [root]",
                 "    while stack:",
                 "        node = stack.pop()",
                 "        visit(node.value)",
                 "        if node.right is not None:",
                 "            stack.append(node.right)",
                 "        if node.left is not None:",
                 "            stack.append(node.left)"},
                {{B::PushRoot, 3}, {B::PopNode, 5}, {B::VisitNode, 6},
                 {B::PushRight, 8}, {B::PushLeft, 10}, {B::TreeWalkDone, 4}}};
    case B::CSharp:
        return {{"static void Dfs(Node? root, Action<int> visit)",
                 "{",
                 "    if (root is null) return;",
                 "    var stack = new Stack<Node>();",
                 "    stack.Push(root);",
                 "    while (stack.Count > 0)",
                 "    {",
                 "        var node = stack.Pop();",
                 "        visit(node.Value);",
                 "        if (node.Right is not null) stack.Push(node.Right);",
                 "        if (node.Left is not null) stack.Push(node.Left);",
                 "    }",
                 "}"},
                {{B::PushRoot, 4}, {B::PopNode, 7}, {B::VisitNode, 8},
                 {B::PushRight, 9}, {B::PushLeft, 10}, {B::TreeWalkDone, 5}}};
    case B::TypeScript:
        return ts;
    case B::JavaScript:
        return untyped(ts, "function dfs(root, visit) {",
                       {{2, "  const stack = [root];"}, {4, "    const node = stack.pop();"}});
    case B::Rust:
        return {{"struct Node {",
                 "    value: i32,",
                 "    left: Option<usize>,",
                 "    right: Option<usize>,",
                 "}",
                 "",
                 "fn dfs(nodes: &[Node], root: Option<usize>, mut visit: impl FnMut(i32)) {",
                 "    let Some(root) = root else { return };",
                 "    let mut stack = vec![root];",
                 "    while let Some(index) = stack.pop() {",
                 "        let node = &nodes[index];",
                 "        visit(node.value);",
                 "        if let Some(right) = node.right {",
                 "            stack.push(right);",
                 "        }",
                 "        if let Some(left) = node.left {",
                 "            stack.push(left);",
                 "        }",
                 "    }",
                 "}"},
                {{B::PushRoot, 8}, {B::PopNode, 9}, {B::VisitNode, 11},
                 {B::PushRight, 13}, {B::PushLeft, 16}, {B::TreeWalkDone, 9}}};
    }
    return {};
}

} // namespace

Listing Backend::listing(int algorithm, int language) {
    switch (algorithm) {
    case Bubble: return bubble(language);
    case Selection: return selection(language);
    case Insertion: return insertion(language);
    case Merge: return merge(language);
    case Quick: return quick(language);
    case BinarySearch: return binarySearch(language);
    case Morris: return morris(language);
    case BreadthFirst: return breadthFirst(language);
    case DepthFirst: return depthFirst(language);
    }
    return {};
}
