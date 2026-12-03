import { describe, it } from "node:test";
import assert from "node:assert/strict";
import { isEmptyPool } from "./chef.ts";

describe("isEmptyPool", () => {
  it("is true when totalWeight is 0", () => {
    assert.equal(
      isEmptyPool({ accPerShare: 0n, totalWeight: 0n, rewardPerSec: 1n, lastSec: 0n }),
      true
    );
    assert.equal(
      isEmptyPool({ accPerShare: 0n, totalWeight: 10n, rewardPerSec: 1n, lastSec: 0n }),
      false
    );
  });
});
