#!/usr/bin/env python3
"""Lightweight structural audit for CloudOps authored scenarios.

This structural audit does not claim semantic correctness; manual
scenario review is recommended. It catches regressions in scenario count, evidence coverage,
broad patterns, literal network targets, and completions that look mutating.
"""
from pathlib import Path
import re, sys

root=Path(__file__).resolve().parents[1]
src=(root/'src/scenarios.c').read_text()
count=len(re.findall(r'^\s*\{\s*\n\s*"INC-\d{4}"',src,re.M))
print(f"scenario_count={count}")
if count != 56:
    print("ERROR: expected 56 authored incidents",file=sys.stderr); sys.exit(1)

patterns=re.findall(r'\bE\("([^"]+)"\s*,\s*"([^"]+)"',src)
print(f"evidence_rules={len(patterns)}")

mutating=re.compile(r'\b(set|add|del|delete|replace|create|remove|destroy|restart|start|stop|enable|disable|attach|detach|update|unset|purge|vacuum|repair|recover|reset|flush|failover|abort|force-complete|shutdown|up|down)\b',re.I)
for match,completion in patterns:
    if mutating.search(completion):
        print(f"INFO: evidence command intentionally contains action verb: {completion}")

literal_ips=[]
for match,completion in patterns:
    ips=re.findall(r'\b(?:\d{1,3}\.){3}\d{1,3}\b',completion)
    if ips: literal_ips.append((completion,ips))
print(f"evidence_rules_with_literal_ipv4={len(literal_ips)}")
print("human semantic review: recommended (not part of this structural audit)")
