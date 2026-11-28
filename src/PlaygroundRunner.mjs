import { closeSync, openSync, readFileSync, writeSync } from "node:fs";
import * as submission from "./Submission.mjs";

const [name, mode] = process.argv.slice(2);
const search = mode === "search";
const cases = readFileSync("cases.txt", "utf8").trimEnd().split("\n")
  .map((line) => line.split(" ").map(Number));
const trace = openSync("trace.jsonl", "w");

function emit(entry) {
  writeSync(trace, JSON.stringify(entry) + "\n");
}

function arrayIndex(key) {
  const index = typeof key === "string" ? Number(key) : NaN;
  return Number.isInteger(index) && index >= 0 && String(index) === key ? index : -1;
}

try {
  for (const [number, [target, ...values]] of cases.entries()) {
    const data = values.slice();
    let operations = 0;
    function record(index, value) {
      if (++operations > 5000) {
        throw new Error("The array operation limit (5000 per case) was exceeded.");
      }
      if (number === 0) emit({ index, value });
    }

    const a = new Proxy(data, {
      get(array, key, receiver) {
        const index = arrayIndex(key);
        if (search && index >= 0 && index < array.length) record(index, null);
        return Reflect.get(array, key, receiver);
      },
      set(array, key, value, receiver) {
        const index = arrayIndex(key);
        if (index >= 0 && Number.isInteger(value) && value >= -2147483648 && value <= 2147483647) {
          record(index, value);
        }
        return Reflect.set(array, key, value, receiver);
      }
    });

    let result = 0;
    if (search) result = submission[name](a, target);
    else if (mode === "merge") submission[name](a, 0, a.length);
    else if (mode === "quick") submission[name](a, 0, a.length - 1);
    else submission[name](a);

    const expected = search
      ? values.flatMap((value, index) => value === target ? [index] : [])
      : values.slice().sort((left, right) => left - right);
    if (search && expected.length === 0) expected.push(-1);
    const actual = search ? result : data;
    const matches = (left, right) => left.length === right.length
      && right.every((value, index) => left[index] === value);
    const valid = search ? expected.includes(result) && matches(data, values) : matches(data, expected);

    if (number === 0) emit({ primary: true, valid, result: valid ? result : -1, values: valid ? data : [] });
    if (!valid) {
      emit({ verdict: true, passed: number, total: cases.length, input: values, target,
        expected: JSON.stringify(expected), actual: String(JSON.stringify(actual) ?? actual) });
      break;
    }
    if (number + 1 === cases.length) emit({ verdict: true, passed: cases.length, total: cases.length });
  }
} finally {
  closeSync(trace);
}
