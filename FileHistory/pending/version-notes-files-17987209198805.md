## scripts/file_history.py
check no longer stops on a pull request that changes a picture, or a source file that is not UTF-8: it reads source files only, and passes over what it cannot read.

## scripts/ci_server_only.py
says whether a pull request changes only server packages, which the Build leaves out

## scripts/tests/test_build_rows.py
a pull request of server packages alone builds no row, and every row says so

## scripts/tests/test_ci_server_only.py
the decision, the merge GitHub checks out, and a search for what the build reads of Server/
