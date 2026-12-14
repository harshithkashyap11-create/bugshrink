# Limitations

- Results describe the configured black-box predicate. An overly broad exit-code selector can accept a different failure with the same status. Combining status and a distinguishing signature narrows the predicate.
- The predicate may be non-monotonic. Greedy, DDMin and hierarchical mode may settle in different local minima. A 1-minimal result can have more elements than a global optimum.
- Intermittence requires stable external state or repeated trials. Unanimity establishes an observed result for those trials. Later executions may vary.
- Exact searches have exponential worst-case cost. Counts beyond the configured input limit produce an incomplete search status. Unresolved feasible smaller candidates leave exact optimality unproven.
- Flat JSON counts root members or array elements. Hierarchical JSON preserves valid syntax and an optional required root key. Full JSON Schema constraints require a target or custom oracle that enforces them. Structural edits have a local transformation scope.
- CSV uses commas, a protected header and consistent column counts. CSV dialect selection and entirely different grammars require a separate input model.
- Checkpoint resume restarts search from the saved candidate and configuration. It remembers neither recursive stack positions nor the cache. It trusts the local checkpoint file and freshly rechecks behaviour.
- Process groups, timeouts, output caps and soft resource limits are lifecycle controls for trusted Linux targets. Descendants that deliberately leave the group fall outside group-based cleanup.
- The peak RSS fields are Linux high-water marks. The BugShrink value covers the invocation, including prior comparison trials. The target field is the largest main-child `wait4` observation for the run. Neither field measures a simultaneous process-tree total.
- Adaptive choices use locally observed productivity, a fixed coarse-trial cap and an execution-cost estimate. Launch scheduling, cache hits and predicate shape can change relative performance.
- Candidate caching reuses complete oracle observations. Classical Dynamic Programming coverage is limited because the reducer has no optimal-substructure recurrence for a general black-box predicate.
