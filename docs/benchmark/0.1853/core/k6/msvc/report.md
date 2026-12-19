# K6 regression check

Overall outcome **pass**

| Scenario | Outcome | First difference or timing ratios |
|---|---|---|
| clean | pass | 1.0016 |
| lookup | regression | id_calls 100 → 101 |
| shift | regression | shifts 2475 → 2549 |
| evaluation | regression | calls 1 → 2 |
| stability | regression | id 272 → 203 |
| slow | regression | 3.2974, 3.3074 |
| replay | pass | 1.0002 |
