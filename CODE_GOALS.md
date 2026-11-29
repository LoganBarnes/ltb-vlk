# Code Goals

Some concepts we should strive for in this project.

## Priority

- Correct
- Easy to read and understand
- Organized
- Maintainable
- Efficient

## Loose Preferences

- Almost always auto.
- Functors over lambdas to avoid capture bugs. Short non-capturing lambdas used once are fine and they can be used in
  tests if they are simple and readable.
- std algorithms or ranges over loops, unless the loop index itself means something (e.g. a heading mark every 5
  degrees).
- Hide away platform-specific code behind a common interface, and use the interface in the rest of the code. Files (and
  specifically headers) should not be filled with platform `#ifdef` blocks when possible.

## Concepts

- **Errors**: Setup that can fail returns a `utils::Result`, and the app says what failed and what to do about it.
  No exceptions. An error message names the thing that failed in the user's terms (a file, a device, a setting), not
  only the expression that was checked.
- **Validity**: Constructed objects should be valid. Initialization that can fail should happen in a static `create`
  function that returns a `utils::Result`. If the object is constructed, it should be valid and ready to use. Nothing
  enforces the rules this depends on, so follow them by hand:
    - Keep handles (e.g. `vk::Device`), not references or pointers to other objects, so objects can be moved.
    - Create dependencies first, and declare members in the order they are created so they are destroyed in reverse.
    - A moved-from object is only destroyed or assigned to.
- **Testing**: Interfaces and fakes should be used at system/external boundaries (windows, the GPU, other processes)
  so the code that uses them can be tested without the real thing. A fake that really works (a window with a
  headless surface) is preferred over a mock that only records calls. Logic that can run without a GPU gets unit
  tests. Code that needs a device gets a GPU test for each way it can be created and each way it can fail. Validation
  errors fail the GPU tests. The example apps aren't tested automatically, so run the ones a change touches.
- **Simplicity**: Code should be as simple as possible. It should not have unnecessary features or complexity. Delete
  code that nothing uses instead of keeping it compiling, and don't add an option or an overload until something
  needs it.
- **RAII**: Users should not be required to call `cleanup` or `close` or `finish_frame()` type functions. As much as
  possible, scoped objects should be used to manage that kind of functionality. This includes GPU/GUI tasks that need to
  be completed after some app specific functionality. If this introduces excessive complexity or confusing code, a
  closing function is acceptable and the results of not calling that function should be well-defined and documented.
- **Platforms**: Linux, macOS and Windows all have to work. Linux (GCC and Clang) and macOS (Apple Clang) are built
  and tested by CI on every push. Windows (MSVC) isn't in CI, so a change to platform-specific code or to the build
  needs a manual build and test run there before it is called done. Say so when that hasn't happened.
