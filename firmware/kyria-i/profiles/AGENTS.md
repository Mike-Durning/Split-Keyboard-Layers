# Controller definitions

Inherits ../AGENTS.md. master.json owns roles and defaults. Only games/*.json ship. resolve.py validates the merged definitions without importing QMK or Windows. generate.py emits deterministic tables and host settings for one catalog. Never edit generated outputs directly. Run python -B profiles/generate.py --check and python -B tests/profiles.py. See ../PROFILES.md.
