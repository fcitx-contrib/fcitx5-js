# JSON conversion

fcitx5-js exchanges JSON with JavaScript at the WebAssembly boundary. That JSON
is part of the API declared in `page/Fcitx5.d.ts`; renaming a key breaks the web
UI.

The rules below follow the
[nlohmann/json documentation](https://json.nlohmann.me/).

## Use `fcitx::json`

`src/json.h` is the single entry point: `fcitx::json`, `parseJson()`,
`dumpJson()`, and the configuration conversion API. Include it (or a header that
includes it) instead of `nlohmann/json.hpp`.

Never write `using json = nlohmann::json;` at global scope, especially not in a
header. It leaks into every translation unit that includes the header.

## Parse at the boundary

Input from JavaScript is untrusted, and an exception must not cross an
`extern "C"` function exported to WebAssembly. Use `parseJson()`:

```cpp
auto parsed = parseJson(jsonText);
if (!parsed) {
    FCITX_ERROR() << "Invalid JSON";
    return;
}
```

Validate the shape (`is_array()`, `is_object()`, `is_string()`, `contains()`)
before converting values. Call `json::parse()` directly only when the exception
is caught in the same function.

## Serialize with `dumpJson()`

Use `dumpJson()` instead of `dump()`. It serializes compactly and replaces invalid
UTF-8 with U+FFFD. Engine text is not guaranteed to be valid UTF-8, and the
default `dump()` would throw `type_error.316` where the error cannot be handled.

## Model project types with `to_json`

Give a project type a `to_json` overload in its own namespace when its JSON form
is stable:

```cpp
struct Candidate {
    std::string text;
    std::string label;
    std::string comment;
};

void to_json(json &j, const Candidate &candidate) {
    j = json{{"label", candidate.label},
             {"text", candidate.text},
             {"comment", candidate.comment}};
}
```

`src/candidate.h` uses this to share the candidate wire format between
`webkeyboard` and `chromepanel`. Do not duplicate the struct and serializer in
each frontend.

Do not define `to_json`/`from_json` for standard containers such as `std::vector`.
The library already handles them, and an overload can conflict with the built-in
one. `std::span` has no built-in conversion, so copy it into an array explicitly:

```cpp
auto actionsJson = json::array();
for (const auto &action : actions) {
    actionsJson.push_back(action);
}
```

## Send keyboard events

Keyboard messages are `{"type": ...}` or `{"type": ..., "data": ...}` envelopes
consumed by `page/keyboard.ts`. Build and send them with the helpers in
`<jstransport.h>` instead of repeating `dumpJson()` and the envelope keys:

```cpp
sendJsonEventToKeyboard(makeEvent("CLEAR"));
sendJsonEventToKeyboard(makeEvent("STATUS_AREA", *statusArea));
```

## Read members without side effects

- `at(key)` for required members; it throws a catchable `out_of_range`.
- `value(key, default)` or `contains(key)` for optional members.
- `find(key)` when the iterator is needed.
- `operator[]` only while building a value or when inserting `null` is intended.
  On a non-const value it inserts a null member. The config UI requires
  `"Children": null` on leaf options, and `mergeSpecAndValue()` depends on it.

Iterate objects by reference to avoid copying values:

```cpp
for (const auto &[key, value] : j.items()) {
    ...
}
```

## Config tree contract

`configToJson()` produces the tree consumed by the configuration UI. Leaf options
must keep `"Children": null`; do not "clean up" that member.
`mergeSpecAndValue()` is the only place that should decide this.
