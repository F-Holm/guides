#!/usr/bin/env bash
# orders.sh FILE: the paid orders, as CSV, and the total.
set -euo pipefail

# -r prints texts as they are, and @csv adds the quotes that a CSV needs.
jq -r '
    def total: [.items[] | .price * .units] | add // 0;

    (.orders | map(select(.paid))) as $paid
    | ["id", "customer", "city", "units", "total"],
      ($paid[] | [.id, .customer.name, .customer.city // "?", ([.items[].units] | add // 0), total]),
      ["", "", "", "", ($paid | map(total) | add // 0 | . * 100 | round / 100)]
    | @csv
' "${1:?usage: orders.sh FILE}"
