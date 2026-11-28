import importlib
import json
import sys


class TracedList(list):
    def __init__(self, values, search, record):
        super().__init__(values)
        self.search = search
        self.record = record

    def __getitem__(self, key):
        value = super().__getitem__(key)
        if self.search:
            indices = range(*key.indices(len(self))) if isinstance(key, slice) else (key % len(self),)
            for index in indices:
                self.record(index, None)
        return value

    def __setitem__(self, key, value):
        if isinstance(key, slice):
            start, stop, stride = key.indices(len(self))
            old_size = len(self)
            super().__setitem__(key, value)
            indices = range(start, len(self)) if len(self) != old_size else range(start, stop, stride)
            for index in indices:
                self.record(index, super().__getitem__(index))
        else:
            super().__setitem__(key, value)
            self.record(key % len(self), value)

    def sort(self, *args, **kwargs):
        self[:] = sorted(self, *args, **kwargs)

    def reverse(self):
        self[:] = reversed(self)


def main(trace, method, mode):
    search = mode == "search"

    def emit(**entry):
        print(json.dumps(entry, allow_nan=False), file=trace, flush=True)

    with open("cases.txt", encoding="utf-8") as file:
        cases = [list(map(int, line.split())) for line in file]

    for number, (target, *values) in enumerate(cases):
        operations = 0

        def record(index, value):
            nonlocal operations
            operations += 1
            if operations > 5000:
                raise RuntimeError("The array operation limit (5000 per case) was exceeded.")
            if number == 0 and (search or type(value) is int and -(2**31) <= value < 2**31):
                emit(index=index, value=value)

        a = TracedList(values, search, record)
        if search:
            result = method(a, target)
            expected = [index for index, value in enumerate(values) if value == target] or [-1]
            actual = result
            valid = type(result) is int and result in expected and list(a) == values
        else:
            if mode in ("merge", "quick"):
                method(a, 0, len(a) - (mode == "quick"))
            else:
                method(a)
            result = 0
            expected = sorted(values)
            actual = list(a)
            valid = actual == expected and all(type(value) is int for value in actual)
        if number == 0:
            emit(primary=True, valid=valid, result=result if valid else -1, values=list(a) if valid else [])
        if not valid:
            emit(verdict=True, passed=number, total=len(cases), input=values, target=target,
                 expected=json.dumps(expected), actual=repr(actual))
            return

    emit(verdict=True, passed=len(cases), total=len(cases))


if __name__ == "__main__":
    with open("trace.jsonl", "w", encoding="utf-8") as trace:
        submission = importlib.import_module("Submission")
        main(trace, getattr(submission, sys.argv[1]), sys.argv[2])
