#include "fmt/core.h"
#include "helpers.hpp"
#include "sqlw/statement.hpp"
#include "wholth/c/error.h"
#include "wholth/c/exec_stmt.h"
#include "exec_stmt_helpers.hpp"
#include <exception>
#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "assert.hpp"

static_assert(nullptr == (void*)NULL);

constexpr int BIND_COUNT = 5;

using bind_t = sqlw::Statement::bindable_t;

class Test_wholth_sql_statements_food_multi_search : public ApplicationAwareTest
{
    void SetUp() override
    {
        ApplicationAwareTest::SetUp();
    }
};

TEST_F(Test_wholth_sql_statements_food_multi_search, should_search_by_title)
{
    struct _Case
    {
        Bindable limit;
        Bindable page;
        Bindable locale_id;
        Bindable title;
        int      expected_count_min;
        int      expected_count_max;
    };
    std::vector<_Case> cases = {
        // 0
        {{"10"}, {"0"}, {"2"}, {"{title}:(ябло*)"}, 1, 20},
        // 1
        {{"10"}, {"0"}, {"1"}, {"{title}:(apple*)"}, 1, 20},
        // 2
        {{"10"}, {"0"}, {"2"}, {"{title}:(масло* сливоч*)"}, 1, 20},
        // 3
        {{"10"}, {"0"}, {"2"}, {"{title}:(Сливоч* масло*)"}, 1, 20},
    };
    size_t i = 0;
    for (const auto& t_case : cases)
    {
        std::string msg = fmt::format(" - case #{} - ", i++);
        // ASSERT_STMT_OK(db::connection(), "SAVEPOINT _savepoint_", [](auto)
        // {});
        const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {
            t_case.limit.v,
            t_case.page.v,
            t_case.locale_id.v,
            t_case.title.v,
            {{nullptr, 0}}};
        wholth_exec_stmt_Args args = {
            .sql_file = wtsv("food_select.sql"),
            .binds_size = BIND_COUNT,
            .binds = binds,
        };
        wholth_exec_stmt_Result* res = nullptr;
        auto                     err = wholth_exec_stmt_Result_new(&res);
        ASSERT_ERR_OK2(err, msg);

        err = wholth_exec_stmt(&args, res);
        ASSERT_ERR_OK2(
            err, msg << wfsv(wholth_exec_stmt_Result_full_error_msg(res)));

        constexpr auto v = wholth_exec_stmt_Result_at;
        int            count = 0;
        try
        {
            count = std::stoi(std::string{wfsv(v(res, 0, 0))});
        }
        catch (std::exception e)
        {
            assert(false);
        }
        ASSERT_GT(count, t_case.expected_count_min)
            << "count of foods in result must be greater than";
        ASSERT_LT(count, t_case.expected_count_max)
            << "count of foods in result must be less than";
        ASSERT_STRNE2("", wfsv(v(res, 1, 0)))
            << "first column of second row of result must not be empty";
    }
}

TEST_F(Test_wholth_sql_statements_food_multi_search, should_search_by_id)
{
    const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {
        {wtsv("1")},  // limit
        {wtsv("0")},  // page
        {wtsv("1")},  // locale_id
        {nullptr, 0}, // title
        {wtsv("1")}   // id
    };
    wholth_exec_stmt_Args args = {
        .sql_file = wtsv("food_select.sql"),
        .binds_size = BIND_COUNT,
        .binds = binds,
    };
    wholth_exec_stmt_Result* res = nullptr;
    auto                     err = wholth_exec_stmt_Result_new(&res);
    ASSERT_ERR_OK(err);

    err = wholth_exec_stmt(&args, res);
    ASSERT_ERR_OK2(err, wfsv(wholth_exec_stmt_Result_full_error_msg(res)));

    constexpr auto v = wholth_exec_stmt_Result_at;
    int            count = 0;
    try
    {
        count = std::stoi(std::string{wfsv(v(res, 0, 0))});
    }
    catch (std::exception e)
    {
        assert(false);
    }
    ASSERT_EQ(count, 1) << "only one food should be found";
    ASSERT_STRNE2("1", wfsv(v(res, 0, 1)))
        << "first column should equal id";
}
