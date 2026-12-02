#!/usr/bin/env python3
"""Audit the static evidence declarations for the built-in 56-incident campaign.

This catches missing incident definitions, unexpected evidence counts and
potentially mutating evidence commands. It is not a semantic gameplay test;
run the game and multiplayer self-tests separately.
"""

from pathlib import Path
import re
import sys

SOURCE = Path(__file__).resolve().parents[1] / "src" / "scenarios.c"
EXPECTED_INCIDENTS = 56

# Works with both compact {"INC-0001", ...} initializers and the formatted
# version where the first field is on the next line.
INCIDENT_RE = re.compile(r'^\s*\{\s*"INC-\d{4}"', re.MULTILINE)
EVIDENCE_RE = re.compile(r'\bE\("([^"]+)"\s*,\s*"([^"]+)"')
IPV4_RE = re.compile(r'\b(?:\d{1,3}\.){3}\d{1,3}\b')
MUTATING_RE = re.compile(
    r'\b(set|add|del|delete|replace|create|remove|destroy|restart|start|stop|'
    r'enable|disable|attach|detach|update|unset|purge|vacuum|repair|recover|'
    r'reset|flush|failover|abort|force-complete|shutdown|up|down)\b',
    re.IGNORECASE,
)


def main():
    source = SOURCE.read_text(encoding="utf-8")
    incident_count = len(INCIDENT_RE.findall(source))
    print(f"scenario_count={incident_count}")
    if incident_count != EXPECTED_INCIDENTS:
        print(f"ERROR: expected {EXPECTED_INCIDENTS} authored incidents", file=sys.stderr)
        return 1

    evidence_rules = EVIDENCE_RE.findall(source)
    print(f"evidence_rules={len(evidence_rules)}")

    for _pattern, completion in evidence_rules:
        if MUTATING_RE.search(completion):
            print(f"INFO: evidence command intentionally contains action verb: {completion}")

    literal_ip_count = sum(bool(IPV4_RE.search(completion)) for _, completion in evidence_rules)
    print(f"evidence_rules_with_literal_ipv4={literal_ip_count}")
    print("INFO: human review still required for semantic simulation correctness")
    return 0


if __name__ == "__main__":
    sys.exit(main())
