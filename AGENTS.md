# Chip model compatibility

Adding or enabling a new chip model must preserve the behavior, defaults,
reset/clock/IRQ behavior, interfaces and existing supported workflows of
every existing chip model. Keep chip-specific state, MMIO/register semantics
and initialization scoped to that model. Do not infer equivalence from
matching peripheral names.

Shared-code changes require an explicit contract review and meaningful
regressions for affected existing models. Before integration, inspect the
exact change scope and run those regressions, including ESP32, ESP32-C3 and
ESP32-S3 when shared Xtensa/ESP infrastructure is touched.

Preserve installed and consumer-pinned runtimes unless their replacement is
separately authorized by the human.
