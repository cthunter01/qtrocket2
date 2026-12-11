# Command-line tool fixtures

Designs for the tests of `QtRocket_cli` (`tests/core/cli/CliTests.cpp`, run in the test process,
and `tests/core/cli/CMakeLists.txt`, which runs the executable and checks its exit codes). They
were written by hand for QtRocket as plain XML, so that a reader sees what they hold. The
examples of `data/examples/` cover everything else the tests run.

| File | What it is | What the tool does with it |
|---|---|---|
| `no-motors.ork` | A design of file version 1.10: a nose cone and a body tube with fins and a motor mount, a flight configuration without motors and one simulation, "Without a motor", of it. | `simulate` runs it, and the flight ends in its first step with a `SIM_ABORT` event, "No motors defined in the simulation", an ordinary abort: exit code 3, with the summary printed and the CSV written all the same. `info` prints it (two configurations: the rocket's default one and the file's). |
| `custom-expressions.ork` | The design of `no-motors.ork` with an Estes A8-3 in its configuration (motor `A8`, digest of the bundled database) and three custom expressions: "Altitude doubled" (`h*2`), "Highest altitude so far" (`max(h[0:t])`) and "Unparsable" (`h)`, which OpenRocket's expression builder refuses but a file can hold); one simulation, "Calm at 0.01 s", without wind at a time step of 0.01 s. The symbols start with `qtrCli`, so that the flight data types the expressions register in the test process find no other test's. | `simulate` runs it with a listener of the expressions, as OpenRocket's run dialog does: the three are the last columns of the CSV: twice the altitude, the highest altitude so far, and in every row NaN for the unparsable one (in OpenRocket the unparsable expression ends the run with an internal error, bug 152). The flight is fresh, so the tests compare the columns with the altitude of the same file and pin no value but those of the launch row. |
| `malformed.ork` | The first 24 lines of `no-motors.ork`: XML that ends inside an element. | The loader refuses it ("Malformed XML in input."): exit code 2. |
| `crlf-lines.txt` | Two lines of text that end with `"\r\n"` (`-text` in `.gitattributes`, so that git never converts them). | Not for the tool: the tests of the test runner `RunCli.cmake` print it (`cmake -E cat`) and copy it, and the runner must report the carriage returns. |

The simulation of `no-motors.ork` leaves the random seed to the tool and needs no motor of the
database, so the abort comes the same with any seed, time step or motor database. That of
`custom-expressions.ork` needs the Estes A8 of the bundled database; without wind, its seed does
not matter.
