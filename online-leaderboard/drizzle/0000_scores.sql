CREATE TABLE submissions (
  attempt TEXT PRIMARY KEY,
  initials TEXT NOT NULL CHECK(length(initials) BETWEEN 1 AND 3),
  points INTEGER NOT NULL CHECK(points BETWEEN 1 AND 999999),
  recorded_at INTEGER NOT NULL
);
--> statement-breakpoint
CREATE INDEX submissions_rank ON submissions (points DESC, recorded_at ASC, attempt ASC);
