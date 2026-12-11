// An error caught and thrown again keeps the trace of where it was made, and ends the script.
function make() {
  return new TypeError("made here");
}
function pass() {
  try {
    throw make();
  } catch (e) {
    throw e;
  }
}
pass();
