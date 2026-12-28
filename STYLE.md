# Style

## Open every file with an establishing shot, then move in

A film often opens on a wide view of the place before it cuts to the people. Files
here work the same way. Someone can stop reading at any line and be missing details,
but never have the wrong idea.

1. **Say what the file is for.** Start with a short comment that also names the main
   function.
2. **Go from wide to close.** Show the data and how it is created, then the main
   function, then whatever supports it. Private helpers go last, and are declared
   near the top.
3. **Finish one level of detail before starting the next.** Don't stop in the middle
   of the main function's story to explain a helper.
4. **Make names and comments true and complete on their own.** Nobody should need a
   later line to correct an earlier one, or another function to explain it.
5. **Notice what interrupts the story.** Parsing and saving often do. Suggest moving
   them to their own file.

If a file has no main function, group related functions and say so at the top.

## Write code that reads plainly

- **Keep the inner workings of a thing inside it.** Code that uses something should ask
  for what it wants, not reach into how it is stored or built.
- **Make code look like what it does.** Choose the plain, familiar form over the compact
  one. Different kinds of checks and steps get their own lines.

## Spaces and bracing

`make format` takes care of spacing and braces.
