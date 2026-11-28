include!("Submission.rs");

mod replay {
    use std::cell::{Cell, RefCell};
    use std::io::Write;
    use std::ops::{Bound, Deref, Index, IndexMut, RangeBounds};

    type Record<'r> = dyn FnMut(usize, Option<i32>) + 'r;

    pub struct TracedArray<'a, 'r> {
        values: &'a mut [i32],
        offset: usize,
        pending: Cell<Option<usize>>,
        record: &'a RefCell<Record<'r>>,
    }

    impl<'a, 'r> TracedArray<'a, 'r> {
        pub fn new(values: &'a mut [i32], record: &'a RefCell<Record<'r>>) -> Self {
            Self { values, offset: 0, pending: Cell::new(None), record }
        }

        fn flush(&self) {
            if let Some(index) = self.pending.take() {
                (self.record.borrow_mut())(self.offset + index, Some(self.values[index]));
            }
        }

        #[track_caller]
        pub fn swap(&mut self, left: usize, right: usize) {
            self.flush();
            self.values.swap(left, right);
            (self.record.borrow_mut())(self.offset + left, Some(self.values[left]));
            if left != right {
                (self.record.borrow_mut())(self.offset + right, Some(self.values[right]));
            }
        }

        pub fn slice(&mut self, range: impl RangeBounds<usize>) -> TracedArray<'_, 'r> {
            self.flush();
            let start = match range.start_bound() {
                Bound::Included(&start) => start,
                Bound::Excluded(&start) => start.checked_add(1).unwrap(),
                Bound::Unbounded => 0,
            };
            let end = match range.end_bound() {
                Bound::Included(&end) => end.checked_add(1).unwrap(),
                Bound::Excluded(&end) => end,
                Bound::Unbounded => self.values.len(),
            };
            TracedArray {
                values: &mut self.values[start..end],
                offset: self.offset + start,
                pending: Cell::new(None),
                record: self.record,
            }
        }

        pub fn copy_from_slice(&mut self, source: &[i32]) {
            self.flush();
            self.values.copy_from_slice(source);
            for (index, value) in source.iter().enumerate() {
                (self.record.borrow_mut())(self.offset + index, Some(*value));
            }
        }

        pub fn as_slice(&self) -> &[i32] {
            self.flush();
            self.values
        }
    }

    impl Deref for TracedArray<'_, '_> {
        type Target = [i32];
        fn deref(&self) -> &Self::Target {
            self.as_slice()
        }
    }

    impl Index<usize> for TracedArray<'_, '_> {
        type Output = i32;
        #[track_caller]
        fn index(&self, index: usize) -> &i32 {
            self.flush();
            let value = &self.values[index];
            (self.record.borrow_mut())(self.offset + index, None);
            value
        }
    }

    impl IndexMut<usize> for TracedArray<'_, '_> {
        #[track_caller]
        fn index_mut(&mut self, index: usize) -> &mut i32 {
            self.flush();
            let value = &mut self.values[index];
            self.pending.set(Some(index));
            value
        }
    }

    impl Drop for TracedArray<'_, '_> {
        fn drop(&mut self) {
            self.flush();
        }
    }

    pub fn run(search: bool, invoke: impl Fn(&mut TracedArray<'_, '_>, i32) -> i32) {
        let cases = std::fs::read_to_string("cases.txt").unwrap();
        let total = cases.lines().count();
        let mut trace = std::fs::File::create("trace.jsonl").unwrap();
        for (number, line) in cases.lines().enumerate() {
            let mut iter = line.split_whitespace().map(|part| part.parse::<i32>().unwrap());
            let target = iter.next().unwrap();
            let input: Vec<_> = iter.collect();
            let mut values = input.clone();
            let mut operations = 0;
            let mut overflow = false;

            let result = {
                let recorder = RefCell::new(|index, value: Option<i32>| {
                    operations += 1;
                    if operations > 5000 {
                        if !std::thread::panicking() && !overflow {
                            overflow = true;
                            panic!("The array operation limit (5000 per case) was exceeded.");
                        }
                        return;
                    }
                    if number == 0 && (search || value.is_some()) {
                        let entry = value.map_or_else(|| "null".to_string(), |value| value.to_string());
                        writeln!(trace, "{{\"index\":{index},\"value\":{entry}}}").unwrap();
                    }
                });
                let mut a = TracedArray::new(&mut values, &recorder);
                let result = invoke(&mut a, target);
                a.flush();
                result
            };

            let (valid, expected, actual) = if search {
                let mut indices: Vec<_> = input.iter().enumerate()
                    .filter_map(|(index, value)| (*value == target).then_some(index as i32)).collect();
                if indices.is_empty() {
                    indices.push(-1);
                }
                (indices.contains(&result), format!("{indices:?}"), result.to_string())
            } else {
                let mut expected = input.clone();
                expected.sort_unstable();
                (values == expected, format!("{expected:?}"), format!("{values:?}"))
            };
            if number == 0 {
                writeln!(trace, "{{\"primary\":true,\"valid\":{valid},\"result\":{result},\"values\":{values:?}}}").unwrap();
            }
            if !valid {
                writeln!(trace, "{{\"verdict\":true,\"passed\":{number},\"total\":{total},\"input\":{input:?},\"target\":{target},\"expected\":{expected:?},\"actual\":{actual:?}}}").unwrap();
                return;
            }
        }
        writeln!(trace, "{{\"verdict\":true,\"passed\":{total},\"total\":{total}}}").unwrap();
    }
}

use replay::TracedArray;

fn main() {
    replay::run(@SEARCH@, |a, _target| { @INVOKE@ });
}
