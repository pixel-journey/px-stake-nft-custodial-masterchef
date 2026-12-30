import { describe, it } from "node:test";
import assert from "node:assert/strict";
import { accrue, deposit, isFullShare, pending, weightShareBps } from "./chef.ts";

describe("empty seconds are not banked, and thirds do not sum to 10000", () => {
  it("drops the reward from five empty seconds", () => {
    const idle = accrue(
      { accPerShare: 0n, totalWeight: 0n, rewardPerSec: 10n, lastSec: 0n },
      5n,
    );
    assert.equal(idle.accPerShare, 0n);
    assert.equal(idle.lastSec, 5n);
    const opened = deposit("alice", idle, null, 1n, 5n);
    assert.equal(pending(opened.pool, opened.stake, 6n), 10n);
  });

  it("floors 1 of 3 to 3333 and 2 of 3 to 6666", () => {
    const pool = { accPerShare: 0n, totalWeight: 3n, rewardPerSec: 1n, lastSec: 0n };
    const one = { owner: "alice", weight: 1n, debt: 0n };
    const two = { owner: "bob", weight: 2n, debt: 0n };
    assert.equal(weightShareBps(one, pool), 3333n);
    assert.equal(weightShareBps(two, pool), 6666n);
    assert.equal(3333n + 6666n, 9999n);
    assert.equal(isFullShare(two, pool), false);
  });
});
