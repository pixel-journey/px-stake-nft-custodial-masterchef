import { describe, it } from "node:test";
import assert from "node:assert/strict";
import { deposit, isEmptyPool, isFullShare, weightShareBps } from "./chef.ts";

describe("isFullShare", () => {
  it("is true when the sole stake holds totalWeight", () => {
    const empty = {
      accPerShare: 0n,
      totalWeight: 0n,
      rewardPerSec: 1n,
      lastSec: 0n,
    };
    assert.equal(isEmptyPool(empty), true);
    const { pool, stake } = deposit("alice", empty, null, 250n, 0n);
    assert.equal(weightShareBps(stake, pool), 10_000n);
    assert.equal(isFullShare(stake, pool), true);
  });
});
