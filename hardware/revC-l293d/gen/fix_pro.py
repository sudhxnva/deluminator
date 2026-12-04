import json, sys
p = sys.argv[1]
d = json.load(open(p))
ds = d.setdefault('board', {}).setdefault('design_settings', {})
sev = ds.setdefault('rule_severities', {})
sev.update({"courtyards_overlap": "warning", "silk_overlap": "ignore", "silk_over_copper": "ignore",
            "silk_edge_clearance": "ignore", "text_height": "ignore", "lib_footprint_mismatch": "ignore", "lib_footprint_issues": "ignore"})
d.setdefault('text_variables', {})['NOTE_LAYERS'] = ("B.Cu = bare tinned wire/solder trails; In1-In4 = insulated Kynar "
    "wires on the solder side (layers only keep DRC honest); F.Cu = top-side jumper; vias = solder joints on bus holes")
json.dump(d, open(p, 'w'), indent=2)
