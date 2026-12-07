import { describe, it } from "node:test";
import assert from "node:assert/strict";
import { deposit, hasPending, pending, type Pool } from "./chef.ts";

describe("hasPending", () => {
  it("is true after accrual with positive rewardPerSec", () => {
    const pool: Pool = {
      accPerShare: 0n,
      totalWeight: 0n,
      rewardPerSec: 10n,
      lastSec: 0n,
    };
    const { pool: p1, stake } = deposit("alice", pool, null, 100n, 0n);
    assert.equal(hasPending(p1, stake, 0n), false);
    assert.equal(pending(p1, stake, 10n) > 0n, true);
    assert.equal(hasPending(p1, stake, 10n), true);
  });
});
