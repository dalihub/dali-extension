# Asynchronous request state tests

Configure with ADAPTOR_SOURCE pointing to the adaptor checkout containing
web-engine-async-request.h, and PKG_CONFIG_PATH selecting the installed
dali3-core. Build with at most -j6, then run ctest --output-on-failure.

The tests exercise the production shared request implementation with native
operations supplied by the test. They cover retained requests, worker submission
before callback return, cancellation versus response entry, callback-removal
draining, stream completion and early stop, invalid header maps, pointer reuse,
abandonment and context revocation. Request body access is checked to reach
the native operation only on the interception callback's thread while that
callback runs.

Shutdown regressions hold a worker inside a native operation while racing
invalidation with context closure in both orders. They cover SetResponse,
SetResponseBody and WriteResponseChunk, with and without an application
cancellation observer (12 combinations). Both teardown paths must wait for the
native operation before returning; retained metadata stays readable afterward,
but further response calls and final wrapper release must not call native code.
The same tests fail against the implementation that removes requests from the
registry before waiting for their per-request gate.

Native-failure tests inject false returns for status, individual/bulk headers
and complete-body submission. They capture error logs with request identity,
check that preparation failures preserve response capability, and verify that
argument/state rejections and normal chunk completion do not emit these errors.

Backend registration is enabled only for OS_TIZEN_TV builds. Device validation
must check the deployed Chromium cancellation-before-release ordering and
context/engine teardown, as well as ECORE/EWK and TCORE/WV dispatch.
