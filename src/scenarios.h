#ifndef SCENARIOS_H
#define SCENARIOS_H

#include <stdint.h>
#include <stddef.h>

typedef enum {
    VIS_LINUX = 0,
    VIS_STORAGE,
    VIS_VLAN,
    VIS_MTU,
    VIS_NIC,
    VIS_NEUTRON,
    VIS_OVN_BINDING,
    VIS_OVN_SB,
    VIS_NOVA,
    VIS_RABBIT,
    VIS_CINDER,
    VIS_CEPH,
    VIS_MULTI
} ScenarioVisual;

typedef struct {
    const char *match;
    const char *completion;
    const char *out1;
    const char *out2;
    uint32_t clue;
    int points;
    const char *flash;
} EvidenceRule;

typedef struct {
    const char *id;
    const char *severity;
    const char *tenant;
    const char *title;
    const char *short_title;
    const char *incident1;
    const char *incident2;
    const char *clue_a;
    const char *clue_b;
    const char *clue_c;
    const char *clue_d;
    uint32_t required_clues;
    const char *root_cause;
    const char *help_tools;
    const char *remediation;
    const char *validation;
    int risk;
    ScenarioVisual visual;
    EvidenceRule evidence[5];
} ScenarioInfo;

const ScenarioInfo *scenario_get(int index);
size_t scenario_count(void);
const EvidenceRule *scenario_match_evidence(int index, const char *cmd);
size_t scenario_collect_completions(int index, const char **out, size_t cap);

#endif
