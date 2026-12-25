#include "odds/error.hpp"
#include "uint64_test_support.hpp"

#include <cstring>

namespace {

void test_error_string_names() {
    expect(std::strcmp(odds::error_string(odds::Error::ok), "ok") == 0, "ok name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_hash_function), "nil_hash_function") == 0,
           "nil_hash_function name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_entry), "nil_entry") == 0,
           "nil_entry name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_combine_function),
                       "nil_combine_function") == 0,
           "nil_combine_function name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_combine_in_place),
                       "nil_combine_in_place") == 0,
           "nil_combine_in_place name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_convolve_function),
                       "nil_convolve_function") == 0,
           "nil_convolve_function name");
    expect(std::strcmp(odds::error_string(odds::Error::nil_convolve_in_place),
                       "nil_convolve_in_place") == 0,
           "nil_convolve_in_place name");
    expect(std::strcmp(odds::error_string(odds::Error::uint64_overflow), "uint64_overflow") == 0,
           "uint64_overflow name");
    expect(std::strcmp(odds::error_string(odds::Error::non_finite_float), "non_finite_float") == 0,
           "non_finite_float name");
    expect(std::strcmp(odds::error_string(odds::Error::negative_weight), "negative_weight") == 0,
           "negative_weight name");
    expect(std::strcmp(odds::error_string(odds::Error::zero_weight), "zero_weight") == 0,
           "zero_weight name");
    expect(std::strcmp(odds::error_string(odds::Error::zero_total), "zero_total") == 0,
           "zero_total name");
    expect(std::strcmp(odds::error_string(odds::Error::empty_operands), "empty_operands") == 0,
           "empty_operands name");
    expect(std::strcmp(odds::error_string(odds::Error::invalid_argument), "invalid_argument") == 0,
           "invalid_argument name");
    expect(std::strcmp(odds::error_string(static_cast<odds::Error>(999)), "unknown") == 0,
           "unknown error name");
}

void test_status_and_mass_results() {
    const odds::Status ok{};
    expect(ok.ok() && static_cast<bool>(ok), "default status is ok");
    const odds::Status fail{odds::Error::zero_weight};
    expect(!fail.ok() && !static_cast<bool>(fail), "failed status is not ok");

    const odds::MassResult mass{};
    expect(mass.status.ok() && mass.mass == 0, "default MassResult");
    const odds::FloatMassResult fmass{};
    expect(fmass.status.ok() && fmass.mass == 0.0, "default FloatMassResult");
    const odds::LongDoubleMassResult ldmass{};
    expect(ldmass.status.ok() && ldmass.mass == 0.0L, "default LongDoubleMassResult");
    const odds::BigIntMassResult bmass{};
    expect(bmass.status.ok() && bmass.mass.is_zero(), "default BigIntMassResult");
}

}  // namespace

int main() {
    test_error_string_names();
    test_status_and_mass_results();
    return finish_tests("error tests");
}
