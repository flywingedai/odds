#include "odds/odds.hpp"
#include "uint64_test_support.hpp"

#include <memory>
#include <string>

namespace {

auto identity_hash = [](const std::string& s) { return s; };

void test_construct_empty() {
    odds::OddsUint64<std::string, std::string, decltype(identity_hash)> o{identity_hash};
    expect(o.size() == 0 && o.total() == 0 && o.entries().empty(), "constructor starts empty");
}

void test_identity_hooks() {
    odds::OddsUint64<int, int, odds::IdentityHash> o{odds::IdentityHash{}};
    expect(o.hash_function(42) == 42, "identity hash");
    expect(o.copy_function(9) == 9, "identity copy");
    expect(o.display_function(7) == "7", "default display");
}

void test_as_reference_copies_hooks_empty() {
    auto hash = [](const std::string& s) { return "k:" + s; };
    auto display = [](const std::string& s) { return "[" + s + "]"; };
    odds::OddsUint64<std::string, std::string, decltype(hash), odds::IdentityCopy, odds::NoHook,
                     odds::NoHook, odds::NoHook, odds::NoHook, decltype(display)>
        base{hash, {}, {}, {}, {}, {}, display};
    expect(base.add("data", 3).ok(), "setup as_reference");
    const auto ref = base.as_reference();
    expect(ref.size() == 0 && ref.total() == 0, "as_reference is empty");
    expect(ref.hash_function("a") == "k:a", "as_reference copies hash");
    expect(ref.display_function("b") == "[b]", "as_reference copies display");
}

void test_constructor_stores_hooks() {
    auto hash = [](const std::string& s) { return "h:" + s; };
    auto copy = [](const std::string& s) { return s; };
    auto combine = [](const std::string& a, const std::string& b) { return a + "|" + b; };
    auto combine_in_place = [](const std::string& a, const std::string&) { return a; };
    using Entry = odds::EntryUint64<std::string, std::string>;
    auto convolve = [](auto*, const Entry&, const Entry&) { return std::vector<Entry>{}; };
    auto convolve_in_place = [](auto*, const Entry&, const Entry&) { return odds::Status{}; };
    auto display = [](const std::string& s) { return "[" + s + "]"; };

    odds::OddsUint64<std::string, std::string, decltype(hash), decltype(copy), decltype(combine),
                     decltype(combine_in_place), decltype(convolve), decltype(convolve_in_place),
                     decltype(display)>
        o{hash, copy, combine, combine_in_place, convolve, convolve_in_place, display};

    expect(o.hash_function("x") == "h:x", "stored hash");
    expect(o.copy_function("y") == "y", "stored copy");
    expect(o.combine_function("a", "b") == "a|b", "stored combine");
    expect(o.combine_in_place("p", "q") == "p", "stored combine in place");
    const Entry dummy{"x", "x", 1};
    expect(o.convolve_function(&o, dummy, dummy).empty(), "stored convolve");
    expect(o.convolve_in_place_hook(&o, dummy, dummy).ok(), "stored convolve in place");
    expect(o.display_function("z") == "[z]", "stored display");
}

void test_copy_hook_runs_on_add() {
    bool called = false;
    auto copy = [&called](const std::string& s) {
        called = true;
        return s;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), decltype(copy)> o{
        identity_hash, copy};
    expect(o.add("x", 1).ok(), "copy hook add");
    expect(called, "constructor copy hook runs");
}

void test_copy_clones_stored_payload() {
    int calls = 0;
    auto copy = [&calls](const std::string& s) {
        ++calls;
        return s;
    };
    odds::OddsUint64<std::string, std::string, decltype(identity_hash), decltype(copy)> o{
        identity_hash, copy};
    expect(o.add("v", 4).ok(), "setup copy clone");
    expect(calls == 1, "insert cloned once");
    const auto snapshot = o.copy();
    expect(calls == 2, "copy applies copy hook to stored payload");
    expect(snapshot.find("v") != nullptr && snapshot.find("v")->data == "v",
           "copy keeps stored payload");
    expect(o.find("v") != nullptr && o.find("v")->data == "v", "original keeps stored payload");
}

void test_copy_detaches_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    auto hash = [](const Payload& p) { return *p; };
    auto copy = [](const Payload& p) { return std::make_shared<std::string>(*p); };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("v"), 1).ok(), "pointer add");
    auto snapshot = o.copy();
    const auto* original = o.find("v");
    const auto* cloned = snapshot.find("v");
    expect(original != nullptr && cloned != nullptr && original->data && cloned->data,
           "pointer payloads present");
    expect(original->data.get() != cloned->data.get(), "copy detaches pointer payload");
    *cloned->data = "changed";
    expect(*original->data == "v", "mutating copy leaves original payload");
}

void test_implicit_copy_clones_pointer_payload() {
    using Payload = std::shared_ptr<std::string>;
    auto hash = [](const Payload& p) { return *p; };
    auto copy = [](const Payload& p) { return std::make_shared<std::string>(*p); };
    odds::OddsUint64<Payload, std::string, decltype(hash), decltype(copy)> o{hash, copy};
    expect(o.add(std::make_shared<std::string>("v"), 1).ok(), "pointer add for implicit copy");
    auto copied = o;
    const auto* original = o.find("v");
    const auto* cloned = copied.find("v");
    expect(original != nullptr && cloned != nullptr && original->data && cloned->data,
           "implicit copy keeps pointer payloads");
    expect(original->data.get() != cloned->data.get(), "implicit copy detaches pointer payload");
    *cloned->data = "changed";
    expect(*original->data == "v", "mutating implicit copy leaves original payload");

    auto assigned = o.as_reference();
    assigned = o;
    const auto* assigned_entry = assigned.find("v");
    expect(assigned_entry != nullptr && assigned_entry->data &&
               assigned_entry->data.get() != original->data.get(),
           "copy assignment detaches pointer payload");
    *assigned_entry->data = "assigned";
    expect(*original->data == "v", "mutating assigned copy leaves original payload");
}

}  // namespace

int main() {
    test_construct_empty();
    test_identity_hooks();
    test_as_reference_copies_hooks_empty();
    test_constructor_stores_hooks();
    test_copy_hook_runs_on_add();
    test_copy_clones_stored_payload();
    test_copy_detaches_pointer_payload();
    test_implicit_copy_clones_pointer_payload();
    return finish_tests("uint64 odds tests");
}
