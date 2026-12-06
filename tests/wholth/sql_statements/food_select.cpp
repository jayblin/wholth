#include "db/db.hpp"
#include "fmt/core.h"
#include "helpers.hpp"
#include "sqlw/statement.hpp"
#include "wholth/c/error.h"
#include "wholth/c/exec_stmt.h"
#include "exec_stmt_helpers.hpp"
#include <gtest/gtest.h>
#include <string>
#include <vector>
#include "assert.hpp"

static_assert(nullptr == (void*)NULL);

constexpr int BIND_COUNT = 4;

using bind_t = sqlw::Statement::bindable_t;

class Test_wholth_sql_statements_food_multi_search : public ApplicationAwareTest
{
    void SetUp() override
    {
        ApplicationAwareTest::SetUp();
    }
};

using it = Test_wholth_sql_statements_food_multi_search;

TEST_F(it, should_report_errors)
{
    struct _Case
    {
        wholth_exec_stmt_Bindable limit;
        wholth_exec_stmt_Bindable page;
        wholth_exec_stmt_Bindable locale_id;
        wholth_exec_stmt_Bindable title;
        int                       expected_count_min;
        int                       expected_count_max;
    };
    std::vector<_Case> cases = {
        // 0
        {{wtsv("10")},
         {wtsv("0")},
         {wtsv("2")},
         {wtsv("{title}:(ябло*)")},
         1,
         20},
        // 1
        {{wtsv("10")},
         {wtsv("0")},
         {wtsv("1")},
         {wtsv("{title}:(apple*)")},
         1,
         20},
        // 2
        {{wtsv("10")},
         {wtsv("0")},
         {wtsv("2")},
         {wtsv("{title}:(масло* сливоч*)")},
         1,
         20},
        // 3
        {{wtsv("10")},
         {wtsv("0")},
         {wtsv("2")},
         {wtsv("{title}:(Сливоч* масло*)")},
         1,
         20},
    };
    size_t i = 0;
    for (const auto& t_case : cases)
    {
        std::string msg = fmt::format(" - case #{} - ", i++);
        // ASSERT_STMT_OK(db::connection(), "SAVEPOINT _savepoint_", [](auto)
        // {});
        const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {
            t_case.limit, t_case.page, t_case.locale_id, t_case.title};
        wholth_exec_stmt_Args args = {
            .sql_file = wtsv("food_select.sql"),
            .binds_size = BIND_COUNT,
            .binds = binds,
        };
        wholth_exec_stmt_Result* res = nullptr;
        auto                     err = wholth_exec_stmt_Result_new(&res);
        ASSERT_ERR_OK2(err, msg);
        err = wholth_exec_stmt(&args, res);
        constexpr auto v = wholth_exec_stmt_Result_at;
        const auto     count = std::stoi(std::string{wfsv(v(res, 0, 0))});
        ASSERT_GT(count, t_case.expected_count_min) << "count of foods in result must be greater than";
        ASSERT_LT(count, t_case.expected_count_max) << "count of foods in result must be less than";
        ASSERT_STRNE2("", wfsv(v(res, 1, 0))) << "first column of second row of result must not be empty";

        ASSERT_ERR_OK2(
            err, msg << wfsv(wholth_exec_stmt_Result_full_error_msg(res)));
    }
}
