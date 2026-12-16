# Contributing to the H3 project

Pull requests and Github issues are welcome!

Planned improvements and changes are discussed in Github issues. Feel free to open a discussion proposing a new one.

## Pull requests

* Please include tests that show the bug is fixed or feature works as intended.
* Please include fuzzer tests for public API functions.
* Please add a description of your change to the Unreleased section of the [changelog](./CHANGELOG.md).
* Please open issues to discuss large features or changes which would break compatibility, before submitting pull requests.
* Please keep H3 compatible with major C compilers, such as GCC, Clang, and MSVC.
* We use the version of clang-format pinned in [dev-requirements.txt](./dev-requirements.txt) for source code formatting. Any install of that major version works, such as a `clang-format-23` package or `pip install -r dev-requirements.txt`; Python is not required. If you have another version the CI job may error on formatting differences.
* Please keep code coverage of the core H3 library at 100%.

Before we can merge your changes, you must agree to the [Uber Contributor License Agreement](https://cla-assistant.io/uber/h3).

Pull requests should have two maintainer approvals if they change the [src/h3lib](./src/h3lib) directory.

## Other ways to contribute

In addition to making pull requests and Github issues on the @uber/h3 repository, there are other ways you can contribute. Here are some suggestions:

* Writing and updating the [documentation website](./website/docs/).
* Writing [bindings](./website/docs/community/bindings.md) for your preferred language or database.
* Writing components so that your preferred GIS, mapping, or visualization system can display H3 indexes.
