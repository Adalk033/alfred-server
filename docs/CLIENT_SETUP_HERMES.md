# Hermes with Alfred

The audited Windows distribution is Hermes 1.0.4, source commit
`3158e0779add50282a6fa69e16e4eb2a26a9a623`. Its project version placeholder does
not identify the installed release. Habitual configuration, credentials, session
database, and installation were not changed.

Use an isolated Hermes home and explicit local custom-provider base URL. Preserve
the real public model ID from Alfred discovery. Set effort only for a model whose
runtime capability advertises that effort. A profile-wide medium setting is not
proof of support for all seven families. Tool capability, native thinking toggle,
effort levels, history and budget must each be checked independently.

The installed local custom-provider history sanitizer sends both
`reasoning_content` and `reasoning` on assistant messages. Alfred's proposed
1.0.16 adapter accepts equal aliases once and keeps `reasoning_content` canonical.
Conflicts, non-assistant usage, invalid types, excessive size, and unknown fields
remain errors. This source adjustment still requires newly compiled HTTP and
real inference validation; do not describe it as a delivered compatibility fix.

`tests/hermes_transport_contract.py --help` runs the production AIAgent component
from an explicitly named installation. It isolates the home, disables toolsets,
restricts Python sockets to a static local fixture, and performs two synthetic
turns. It verifies equal reasoning carriers without publishing their contents.
This is component transport evidence, not CLI/gateway, tool execution, compaction,
cancellation, or native-model certification. Full CLI validation remains pending.

Do not use an unspecified `--toolsets` value as proof that tools are disabled;
the installed CLI may interpret an empty argument as its default toolsets. Do not
start or stop the user's habitual gateway for a test. Scope any test gateway to an
owned temporary profile and stop only its verified processes.

See [the interoperability matrix](architecture/CLIENT_INTEROPERABILITY.md) for
observed errors, evidence boundaries and remaining criteria.
