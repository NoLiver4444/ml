#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <stdexcept>
#include <type_traits>

#include <ml/core/vector.hpp>
#include <ml/tensor/tensor.hpp>

namespace {

using ml::Tensor;

struct ArithmeticCase {
    const char* name;
    char op;
    std::array<int, 4> expected;
    std::array<int, 4> self_expected;
    double fractional_expected;
};

constexpr std::array<int, 4> kA{12, 8, 6, 4};
constexpr std::array<int, 4> kB{3, 2, 2, 4};

template <typename T>
Tensor<T> apply(char op, const Tensor<T>& a, const Tensor<T>& b) {
    switch (op) {
        case '+': return a + b;
        case '-': return a - b;
        case '*': return a * b;
        case '/': return a / b;
        default: throw std::logic_error("Unknown test operation");
    }
}

template <typename T>
Tensor<T>& apply_inplace(char op, Tensor<T>& a, const Tensor<T>& b) {
    switch (op) {
        case '+': return a += b;
        case '-': return a -= b;
        case '*': return a *= b;
        case '/': return a /= b;
        default: throw std::logic_error("Unknown test operation");
    }
}

template <typename T, std::size_t N>
void expect_tensor(const Tensor<T>& tensor,
                   const Vector<std::size_t>& shape,
                   const Vector<std::size_t>& strides,
                   const std::array<T, N>& values) {
    EXPECT_EQ(tensor.shape(), shape);
    EXPECT_EQ(tensor.strides(), strides);
    EXPECT_EQ(tensor.ndim(), shape.size());
    EXPECT_EQ(tensor.empty(), N == 0);
    ASSERT_EQ(tensor.size(), N);

    if constexpr (N > 0) {
        ASSERT_NE(tensor.data(), nullptr);

        for (std::size_t i = 0; i < N; ++i) {
            SCOPED_TRACE(i);

            if constexpr (std::is_same_v<T, float>) {
                EXPECT_FLOAT_EQ(tensor.data()[i], values[i]);
            } else if constexpr (std::is_same_v<T, double>) {
                EXPECT_DOUBLE_EQ(tensor.data()[i], values[i]);
            } else {
                EXPECT_EQ(tensor.data()[i], values[i]);
            }
        }
    }
}

class TensorArithmeticTest : public ::testing::TestWithParam<ArithmeticCase> {
protected:
    void check_rank(const Vector<std::size_t>& shape,
                    const Vector<std::size_t>& strides) {
        Tensor<int> a(shape);
        Tensor<int> b(shape);

        ASSERT_EQ(a.size(), kA.size());
        ASSERT_EQ(b.size(), kB.size());

        for (std::size_t i = 0; i < kA.size(); ++i) {
            a.data()[i] = kA[i];
            b.data()[i] = kB[i];
        }

        const auto* old_a_data = a.data();
        const auto* old_b_data = b.data();
        const auto& param = GetParam();

        // Ordinary operator: result is independent, inputs stay unchanged.
        const auto result = apply(param.op, a, b);

        expect_tensor(result, shape, strides, param.expected);
        expect_tensor(a, shape, strides, kA);
        expect_tensor(b, shape, strides, kB);
        EXPECT_EQ(a.data(), old_a_data);
        EXPECT_EQ(b.data(), old_b_data);
        EXPECT_NE(result.data(), a.data());
        EXPECT_NE(result.data(), b.data());

        // Compound operator: modifies a in place and returns a reference.
        auto& ref = apply_inplace(param.op, a, b);

        EXPECT_EQ(&ref, &a);
        EXPECT_EQ(a.data(), old_a_data);
        EXPECT_EQ(b.data(), old_b_data);
        expect_tensor(a, shape, strides, param.expected);
        expect_tensor(b, shape, strides, kB);
    }

    void check_shape_mismatch(const Vector<std::size_t>& left_shape,
                              const Vector<std::size_t>& right_shape) {
        Tensor<int> a(left_shape, 12);
        Tensor<int> b(right_shape, 3);

        const auto left_strides = a.strides();
        const auto right_strides = b.strides();
        const auto left_size = a.size();
        const auto right_size = b.size();
        const auto* old_a_data = a.data();
        const auto* old_b_data = b.data();
        const auto op = GetParam().op;

        EXPECT_THROW(apply(op, a, b), std::invalid_argument);
        EXPECT_THROW(apply_inplace(op, a, b), std::invalid_argument);

        EXPECT_EQ(a.shape(), left_shape);
        EXPECT_EQ(b.shape(), right_shape);
        EXPECT_EQ(a.strides(), left_strides);
        EXPECT_EQ(b.strides(), right_strides);
        EXPECT_EQ(a.data(), old_a_data);
        EXPECT_EQ(b.data(), old_b_data);
        ASSERT_EQ(a.size(), left_size);
        ASSERT_EQ(b.size(), right_size);

        for (std::size_t i = 0; i < left_size; ++i) {
            EXPECT_EQ(a.data()[i], 12);
        }
        for (std::size_t i = 0; i < right_size; ++i) {
            EXPECT_EQ(b.data()[i], 3);
        }
    }

    template <typename T>
    void check_floating_point() {
        const Vector<std::size_t> shape{2};
        const Vector<std::size_t> strides{1};

        Tensor<T> a(shape, T{2.5});
        Tensor<T> b(shape, T{1.25});
        const T expected = static_cast<T>(GetParam().fractional_expected);

        const std::array<T, 2> original_a{T{2.5}, T{2.5}};
        const std::array<T, 2> original_b{T{1.25}, T{1.25}};
        const std::array<T, 2> output{expected, expected};

        const auto* old_data = a.data();
        const auto op = GetParam().op;

        const auto result = apply(op, a, b);
        expect_tensor(result, shape, strides, output);
        expect_tensor(a, shape, strides, original_a);
        expect_tensor(b, shape, strides, original_b);

        auto& ref = apply_inplace(op, a, b);
        EXPECT_EQ(&ref, &a);
        EXPECT_EQ(a.data(), old_data);
        expect_tensor(a, shape, strides, output);
        expect_tensor(b, shape, strides, original_b);
    }
};

TEST_P(TensorArithmeticTest, Rank1) {
    check_rank({4}, {1});
}

TEST_P(TensorArithmeticTest, Rank2) {
    check_rank({2, 2}, {2, 1});
}

TEST_P(TensorArithmeticTest, Rank3) {
    check_rank({2, 1, 2}, {2, 2, 1});
}

TEST_P(TensorArithmeticTest, Rank4) {
    check_rank({1, 2, 2, 1}, {4, 2, 1, 1});
}

TEST_P(TensorArithmeticTest, Scalars) {
    const Vector<std::size_t> shape{};
    const Vector<std::size_t> strides{};
    Tensor<int> a(shape, 12);
    Tensor<int> b(shape, 3);
    const auto& param = GetParam();
    const auto* old_data = a.data();
    const std::array<int, 1> output{param.expected[0]};

    const auto result = apply(param.op, a, b);

    expect_tensor(result, shape, strides, output);
    ASSERT_EQ(result.size(), 1);
    EXPECT_EQ(result(), output[0]);
    expect_tensor(a, shape, strides, std::array<int, 1>{12});
    expect_tensor(b, shape, strides, std::array<int, 1>{3});

    auto& ref = apply_inplace(param.op, a, b);

    EXPECT_EQ(&ref, &a);
    EXPECT_EQ(a.data(), old_data);
    expect_tensor(a, shape, strides, output);
    expect_tensor(b, shape, strides, std::array<int, 1>{3});
}

TEST_P(TensorArithmeticTest, ZeroSizedTensors) {
    const Vector<std::size_t> shape{2, 0, 3};
    const Vector<std::size_t> strides{0, 3, 1};
    const std::array<int, 0> values{};

    Tensor<int> a(shape);
    Tensor<int> b(shape);
    const auto* old_data = a.data();
    const auto op = GetParam().op;

    const auto result = apply(op, a, b);
    expect_tensor(result, shape, strides, values);
    expect_tensor(a, shape, strides, values);
    expect_tensor(b, shape, strides, values);

    auto& ref = apply_inplace(op, a, b);
    EXPECT_EQ(&ref, &a);
    EXPECT_EQ(a.data(), old_data);
    expect_tensor(a, shape, strides, values);
    expect_tensor(b, shape, strides, values);
}

TEST_P(TensorArithmeticTest, DefaultTensorThrows) {
    Tensor<int> a;
    Tensor<int> b;
    Tensor<int> scalar({}, 42);
    const auto op = GetParam().op;
    const auto* old_scalar_data = scalar.data();

    EXPECT_THROW(apply(op, a, b), std::invalid_argument);
    EXPECT_THROW(apply(op, a, scalar), std::invalid_argument);
    EXPECT_THROW(apply(op, scalar, a), std::invalid_argument);

    EXPECT_THROW(apply_inplace(op, a, b), std::invalid_argument);
    EXPECT_THROW(apply_inplace(op, a, scalar), std::invalid_argument);
    EXPECT_THROW(apply_inplace(op, scalar, a), std::invalid_argument);

    expect_tensor(a, {}, {}, std::array<int, 0>{});
    expect_tensor(b, {}, {}, std::array<int, 0>{});
    expect_tensor(scalar, {}, {}, std::array<int, 1>{42});
    EXPECT_EQ(scalar.data(), old_scalar_data);
}

TEST_P(TensorArithmeticTest, ShapeMismatchSameSize) {
    check_shape_mismatch({2, 3}, {3, 2});
}

TEST_P(TensorArithmeticTest, ShapeMismatchDifferentRank) {
    check_shape_mismatch({6}, {2, 3});
}

TEST_P(TensorArithmeticTest, ShapeMismatchDifferentSize) {
    check_shape_mismatch({2, 3}, {2, 4});
}

TEST_P(TensorArithmeticTest, ShapeMismatchEmptyTensors) {
    check_shape_mismatch({2, 0, 3}, {0, 6});
}

TEST_P(TensorArithmeticTest, SelfOperation) {
    const Vector<std::size_t> shape{2, 2};
    const Vector<std::size_t> strides{2, 1};
    Tensor<int> a(shape);
    ASSERT_EQ(a.size(), kA.size());

    for (std::size_t i = 0; i < kA.size(); ++i) {
        a.data()[i] = kA[i];
    }

    const auto* old_data = a.data();
    const auto& param = GetParam();

    const auto result = apply(param.op, a, a);
    expect_tensor(result, shape, strides, param.self_expected);
    expect_tensor(a, shape, strides, kA);

    auto& ref = apply_inplace(param.op, a, a);
    EXPECT_EQ(&ref, &a);
    EXPECT_EQ(a.data(), old_data);
    expect_tensor(a, shape, strides, param.self_expected);
}

TEST_P(TensorArithmeticTest, Float) {
    check_floating_point<float>();
}

TEST_P(TensorArithmeticTest, Double) {
    check_floating_point<double>();
}

INSTANTIATE_TEST_SUITE_P(
    Elementwise,
    TensorArithmeticTest,
    ::testing::Values(
        ArithmeticCase{"Addition", '+', {15, 10, 8, 8}, {24, 16, 12, 8}, 3.75},
        ArithmeticCase{"Subtraction", '-', {9, 6, 4, 0}, {0, 0, 0, 0}, 1.25},
        ArithmeticCase{"Multiplication", '*', {36, 16, 12, 16}, {144, 64, 36, 16}, 3.125},
        ArithmeticCase{"Division", '/', {4, 4, 3, 1}, {1, 1, 1, 1}, 2.0}
    ),
    [](const ::testing::TestParamInfo<ArithmeticCase>& param_info) {
        return param_info.param.name;
    }
);

// Division has additional failure cases not shared by other operators.

void check_division_by_zero(std::size_t zero_index) {
    const Vector<std::size_t> shape{4};
    const Vector<std::size_t> strides{1};
    Tensor<int> a(shape);
    Tensor<int> b(shape);
    auto divisors = kB;
    divisors.at(zero_index) = 0;

    ASSERT_EQ(a.size(), kA.size());
    ASSERT_EQ(b.size(), divisors.size());

    for (std::size_t i = 0; i < kA.size(); ++i) {
        a.data()[i] = kA[i];
        b.data()[i] = divisors[i];
    }

    const auto* old_a_data = a.data();
    const auto* old_b_data = b.data();

    EXPECT_THROW(a / b, std::domain_error);
    expect_tensor(a, shape, strides, kA);
    expect_tensor(b, shape, strides, divisors);

    EXPECT_THROW(a /= b, std::domain_error);
    expect_tensor(a, shape, strides, kA);
    expect_tensor(b, shape, strides, divisors);

    EXPECT_EQ(a.data(), old_a_data);
    EXPECT_EQ(b.data(), old_b_data);
}

TEST(TensorDivisionTest, ZeroAtBeginningThrows) {
    check_division_by_zero(0);
}

TEST(TensorDivisionTest, ZeroInMiddleThrows) {
    check_division_by_zero(2);
}

TEST(TensorDivisionTest, ZeroAtEndThrows) {
    check_division_by_zero(3);
}

TEST(TensorDivisionTest, ShapeMismatchTakesPriorityOverZero) {
    Tensor<int> a({2, 3}, 12);
    Tensor<int> b({4, 5}, 0);
    const auto* old_a_data = a.data();
    const auto* old_b_data = b.data();

    EXPECT_THROW(a / b, std::invalid_argument);
    EXPECT_THROW(a /= b, std::invalid_argument);

    expect_tensor(a, {2, 3}, {3, 1}, std::array<int, 6>{12, 12, 12, 12, 12, 12});
    expect_tensor(b, {4, 5}, {5, 1}, std::array<int, 20>{});
    EXPECT_EQ(a.data(), old_a_data);
    EXPECT_EQ(b.data(), old_b_data);
}

TEST(TensorDivisionTest, SelfDivisionWithZeroThrows) {
    Tensor<int> a({3}, 12);
    a(1) = 0;
    const auto* old_data = a.data();
    const std::array<int, 3> original{12, 0, 12};

    EXPECT_THROW(a / a, std::domain_error);
    expect_tensor(a, {3}, {1}, original);
    EXPECT_THROW(a /= a, std::domain_error);
    expect_tensor(a, {3}, {1}, original);
    EXPECT_EQ(a.data(), old_data);
}

TEST(TensorDivisionTest, ScalarZeroThrows) {
    Tensor<int> a({}, 42);
    const Tensor<int> zero({}, 0);
    const auto* old_data = a.data();

    EXPECT_THROW(a / zero, std::domain_error);
    EXPECT_THROW(a /= zero, std::domain_error);

    expect_tensor(a, {}, {}, std::array<int, 1>{42});
    expect_tensor(zero, {}, {}, std::array<int, 1>{0});
    EXPECT_EQ(a.data(), old_data);
}

TEST(TensorDivisionTest, FloatingPointNegativeZeroThrows) {
    Tensor<float> a({2}, 2.5f);
    Tensor<float> b({2}, 1.25f);
    b(1) = -0.0f;
    const auto* old_data = a.data();

    EXPECT_THROW(a / b, std::domain_error);
    EXPECT_THROW(a /= b, std::domain_error);

    expect_tensor(a, {2}, {1}, std::array<float, 2>{2.5f, 2.5f});
    expect_tensor(b, {2}, {1}, std::array<float, 2>{1.25f, -0.0f});
    EXPECT_EQ(a.data(), old_data);
}

TEST(TensorDivisionTest, IntegerDivisionTruncatesTowardZero) {
    Tensor<int> a({2}, 7);
    a(1) = -7;
    const Tensor<int> b({2}, 2);
    const std::array<int, 2> expected{3, -3};
    const auto* old_data = a.data();

    const auto result = a / b;
    expect_tensor(result, {2}, {1}, expected);
    expect_tensor(a, {2}, {1}, std::array<int, 2>{7, -7});

    a /= b;
    expect_tensor(a, {2}, {1}, expected);
    EXPECT_EQ(a.data(), old_data);
}

}  // namespace
