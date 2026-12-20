#include "db/db.hpp"
#include "helpers.hpp"
#include "sqlw/statement.hpp"
#include "wholth/c/error.h"
#include "wholth/c/exec_stmt.h"
#include "exec_stmt_helpers.hpp"
#include <gtest/gtest.h>
#include "assert.hpp"

static_assert(nullptr == (void*)NULL);

constexpr int BIND_COUNT = 1;

using bind_t = sqlw::Statement::bindable_t;

class Test_wholth_sql_statements_food_nutrient_recalc
    : public ApplicationAwareTest
{
    void SetUp() override
    {
        ApplicationAwareTest::SetUp();

        auto& con = db::connection();

        // food_id(recipe_step_id)
        //
        //            1(1)                 10(5)
        //            |                     |
        //   --------------------          11
        //  |         |          |
        //  2         3          4(3)
        //                       |
        //                       7(4)
        //                       |
        //                       8
        ASSERT_STMT_OK(
            con,
            "INSERT INTO recipe_step (id,recipe_id,seconds) VALUES "
            "(1,1,600),"
            // Кейса, когда у еды есть несколько связанных сущностей
            // recipe_step, пока считаем невозможеным.
            // "(2,1,600),"
            "(3,4,600),"
            "(4,7,600),"
            "(5,10,600)",
            [](auto) {});

        ASSERT_STMT_OK(
            con,
            "INSERT INTO recipe_step_food "
            "(recipe_step_id,food_id,canonical_mass) "
            "VALUES "
            "(1,2,200),"
            "(1,3,300),"
            "(1,4,400),"
            // "(2,4,400),"
            // "(2,5,500),"
            // "(2,6,600),"
            "(3,7,700),"
            "(4,8,800),"
            "(5,11,1100)",
            [](auto) {});

        ASSERT_STMT_OK(
            con,
            "INSERT INTO nutrient (id,unit,position) VALUES "
            "(1,'KCAL',10),"
            "(2,'KCAL',11),"
            "(3,'G',12),"
            "(4,'G',20),"
            "(5,'G',30),"
            "(6,'G',40),"
            "(7,'G',41),"
            "(8,'G',50),"
            "(9,'G',60),"
            "(10,'G',61) "
            "ON CONFLICT DO UPDATE SET "
            "unit=excluded.unit, position=excluded.unit",
            [](auto) {});
        ASSERT_STMT_OK(con, "DELETE FROM food_nutrient", [](auto) {});
        ASSERT_STMT_OK(
            con,
            "INSERT INTO food_nutrient(food_id,nutrient_id,value) VALUES "
            "(2,1, 20),"
            "(2,2, 20),"
            "(2,3, 20),"
            "(2,4, 20),"
            "(2,5, 20),"
            "(2,6, 20),"
            "(2,7, 20),"
            "(2,8, 20),"
            "(2,9, 20),"
            "(2,10,20),"

            "(3,1, 30),"
            "(3,2, 30),"
            /* "(3,3, 30)," */
            "(3,4, 30),"
            "(3,5, 30),"
            "(3,6, 30),"
            "(3,7, 30),"
            "(3,8, 30),"
            "(3,9, 30),"
            "(3,10,30),"

            "(4,1, 40),"
            "(4,2, 40),"
            "(4,3, 40),"
            "(4,4, 40),"
            /* "(4,5, 40)," */
            "(4,6, 40),"
            "(4,7, 40),"
            "(4,8, 40),"
            "(4,9, 40),"
            "(4,10,40),"

            "(5,1, 50),"
            "(5,2, 50),"
            "(5,3, 50),"
            "(5,4, 50),"
            "(5,5, 50),"
            "(5,6, 50),"
            "(5,7, 50),"
            "(5,8, 50),"
            "(5,9, 50),"
            "(5,10,50),"

            "(6,1, 60),"
            "(6,2, 60),"
            "(6,3, 60),"
            "(6,4, 60),"
            "(6,5, 60),"
            "(6,6, 60),"
            "(6,7, 60),"
            "(6,8, 60),"
            "(6,9, 60),"
            "(6,10,60),"

            "(7,1, 70),"
            "(7,2, 70),"
            "(7,3, 70),"
            "(7,4, 70),"
            "(7,5, 70),"
            "(7,6, 70),"
            "(7,7, 70),"
            "(7,8, 70),"
            "(7,9, 70),"
            "(7,10,70),"

            "(8,1, 80),"
            "(8,2, 80),"
            "(8,3, 80),"
            "(8,4, 80),"
            "(8,5, 80),"
            "(8,6, 80),"
            "(8,7, 80),"
            "(8,8, 80),"
            "(8,9, 80),"
            "(8,10,80),"

            "(9,1, 90),"
            "(9,2, 90),"
            "(9,3, 90),"
            "(9,4, 90),"
            "(9,5, 90),"
            "(9,6, 90),"
            "(9,7, 90),"
            "(9,8, 90),"
            "(9,9, 90),"
            "(9,10,90),"

            "(10,1, 100),"
            "(10,2, 100),"
            "(10,3, 100),"
            "(10,4, 100),"
            "(10,5, 100),"
            "(10,6, 100),"
            "(10,7, 100),"
            "(10,8, 100),"
            "(10,9, 100),"
            "(10,10,100),"

            "(11,3, 1103)",
            [](auto) {});
    }
};

struct Bindable
{
    wholth_exec_stmt_Bindable v;
    Bindable(std::string_view sv)
    {
        this->v = {wtsv(sv)};
    }
};

TEST_F(
    Test_wholth_sql_statements_food_nutrient_recalc,
    should_recalculate_based_on_ingredients)
{
    auto& con = db::connection();

    ASSERT_STMT_OK(
        con, "UPDATE food SET calibrated_mass = NULL WHERE id = 1", [](auto) {
        });

    const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {Bindable{"1"}.v};
    wholth_exec_stmt_Args           args = {
                  .sql_file = wtsv("food_nutrients_recalc.sql"),
                  .binds_size = BIND_COUNT,
                  .binds = binds,
    };
    wholth_exec_stmt_Result* res = nullptr;
    auto                     err = wholth_exec_stmt_Result_new(&res);
    ASSERT_ERR_OK(err);

    err = wholth_exec_stmt(&args, res);
    ASSERT_ERR_OK(err);

    auto row_count = wholth_exec_stmt_Result_row_count(res);

    ASSERT_EQ(7, row_count)
        << "Кол-во изменённых нутриентов должно быть такое вот";

    // std::cout << "row_count: " << row_count << '\n';

    std::stringstream ss;
    ASSERT_STMT_OK(
        db::connection(),
        R"sql(
        SELECT
            n.id AS id,
            ROUND(fn.value, 2) AS value
        FROM food_nutrient fn
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE fn.food_id = 1
        ORDER BY n.position ASC
        )sql",
        [&](auto e) { ss << e.column_name << ":" << e.column_value << ';'; });
    // Amount of nutrient in 100 grams of recipe is:
    //      Σ(CanonicalMass_i * NutrientValue_i)
    //     --------------------------------------
    //              Σ(CanonicalMass_i)
    // Where:
    // - CanonicalMass_i is mass of ingredient number i in a recipe step;
    // - NutrientValue_i is the amount of nutrient in 100 grams of
    //   ingredient number i in a recipe step.
    //
    //   Example for nutrient id = 1:
    //      (200*20 + 300*30 + 400*40)
    //    ------------------------------
    //          (200 + 300 + 400)
    //
    //
    // The function must assume that each ingredient has its nutrient value
    // already calculated, so recursion only 1 level deep.
    ASSERT_STREQ2(
        "id:1;value:32.22;"
        "id:2;value:32.22;"
        "id:4;value:32.22;"
        "id:6;value:32.22;"
        "id:7;value:32.22;"
        "id:8;value:32.22;"
        "id:9;value:32.22;",
        ss.str());

    // for (auto i = 0; i < row_count; i++)
    // {
    //     for (auto j = 0; j < 5; j++)
    //     {
    //         std::cout << ">" << j << ": "
    //                   << wfsv(wholth_exec_stmt_Result_at(res, i, j)) << '\n';
    //     }
    // }
}

TEST_F(
    Test_wholth_sql_statements_food_nutrient_recalc,
    should_remove_if_ingredinents_miss_some)
{
    auto& con = db::connection();

    ASSERT_STMT_OK(
        con, "UPDATE food SET calibrated_mass = NULL WHERE id = 2", [](auto) {
        });

    {
        std::stringstream ss;
        ASSERT_STMT_OK(
            db::connection(),
            R"sql(
        SELECT
            n.id AS id,
            ROUND(fn.value, 2) AS value
        FROM food_nutrient fn
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE fn.food_id = 10
        ORDER BY n.position ASC
        )sql",
            [&](auto e) {
                ss << e.column_name << ":" << e.column_value << ';';
            });
        ASSERT_STREQ2(
            "id:1;value:100;"
            "id:2;value:100;"
            "id:3;value:100;"
            "id:4;value:100;"
            "id:5;value:100;"
            "id:6;value:100;"
            "id:7;value:100;"
            "id:8;value:100;"
            "id:9;value:100;"
            "id:10;value:100;",
            ss.str());
    }

    const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {Bindable{"10"}.v};
    wholth_exec_stmt_Args           args = {
                  .sql_file = wtsv("food_nutrients_recalc.sql"),
                  .binds_size = BIND_COUNT,
                  .binds = binds,
    };
    wholth_exec_stmt_Result* res = nullptr;
    auto                     err = wholth_exec_stmt_Result_new(&res);
    ASSERT_ERR_OK(err);

    err = wholth_exec_stmt(&args, res);
    ASSERT_ERR_OK(err);

    auto row_count = wholth_exec_stmt_Result_row_count(res);

    ASSERT_EQ(1, row_count)
        << "Кол-во изменённых нутриентов должно быть такое вот";

    std::stringstream ss;
    ASSERT_STMT_OK(
        db::connection(),
        R"sql(
        SELECT
            n.id AS id,
            ROUND(fn.value, 2) AS value
        FROM food_nutrient fn
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE fn.food_id = 10
        ORDER BY n.position ASC
        )sql",
        [&](auto e) { ss << e.column_name << ":" << e.column_value << ';'; });
    ASSERT_STREQ2(
        // "id:1;value:100;"
        // "id:2;value:100;"
        "id:3;value:1103;"
        // "id:4;value:100;"
        // "id:5;value:100;"
        // "id:6;value:100;"
        // "id:7;value:100;"
        // "id:8;value:100;"
        // "id:9;value:100;"
        // "id:10;value:100;",
        ,
        ss.str());
}

TEST_F(
    Test_wholth_sql_statements_food_nutrient_recalc,
    should_recalculate_based_on_calibrated_mass)
{
    auto& con = db::connection();

    // Case when mass decreased after prep
    ASSERT_STMT_OK(
        con, "UPDATE food SET calibrated_mass = 67 WHERE id = 1", [](auto) {});

    const wholth_exec_stmt_Bindable binds[BIND_COUNT] = {Bindable{"1"}.v};
    wholth_exec_stmt_Args           args = {
                  .sql_file = wtsv("food_nutrients_recalc.sql"),
                  .binds_size = BIND_COUNT,
                  .binds = binds,
    };
    wholth_exec_stmt_Result* res = nullptr;
    auto                     err = wholth_exec_stmt_Result_new(&res);
    ASSERT_ERR_OK(err);

    err = wholth_exec_stmt(&args, res);
    ASSERT_ERR_OK(err);

    auto row_count = wholth_exec_stmt_Result_row_count(res);

    ASSERT_EQ(7, row_count)
        << "Кол-во изменённых нутриентов должно быть такое вот";

    // std::cout << "row_count: " << row_count << '\n';

    std::stringstream ss;
    ASSERT_STMT_OK(
        db::connection(),
        R"sql(
        SELECT
            n.id AS id,
            ROUND(fn.value, 2) AS value
        FROM food_nutrient fn
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE fn.food_id = 1
        ORDER BY n.position ASC
        )sql",
        [&](auto e) { ss << e.column_name << ":" << e.column_value << ';'; });
    // Amount of nutrient in 100 grams of recipe is:
    //   Σ(CanonicalMass_i * NutrientValue_i)
    //  --------------------------------------
    //            CalibratedMass
    // Where:
    // - CanonicalMass_i is mass of ingredient number i in a recipe step;
    // - NutrientValue_i is the amount of nutrient in 100 grams of
    //   ingredient number i in a recipe step;
    // - CalibratedMass is mass of recipe after preparation.
    //
    //   Example for nutrient id = 1:
    //      (200*20 + 300*30 + 400*40)
    //    -----------------------------
    //           CalibratedMass
    //
    //
    // The function must assume that each ingredient has its nutrient value
    // already calculated, so recursion only 1 level deep.
    ASSERT_STREQ2(
        "id:1;value:432.84;"
        "id:2;value:432.84;"
        "id:4;value:432.84;"
        "id:6;value:432.84;"
        "id:7;value:432.84;"
        "id:8;value:432.84;"
        "id:9;value:432.84;",
        ss.str());

    // Case when mass increased after prep
    ASSERT_STMT_OK(
        con, "UPDATE food SET calibrated_mass = 1000 WHERE id = 1", [](auto) {
        });

    err = wholth_exec_stmt(&args, res);
    ASSERT_ERR_OK(err);

    row_count = wholth_exec_stmt_Result_row_count(res);

    ASSERT_EQ(7, row_count)
        << "Кол-во изменённых нутриентов должно быть такое вот";

    ss = {};
    ASSERT_STMT_OK(
        db::connection(),
        R"sql(
        SELECT
            n.id AS id,
            ROUND(fn.value, 2) AS value
        FROM food_nutrient fn
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE fn.food_id = 1
        ORDER BY n.position ASC
        )sql",
        [&](auto e) { ss << e.column_name << ":" << e.column_value << ';'; });
    ASSERT_STREQ2(
        "id:1;value:29;"
        "id:2;value:29;"
        "id:4;value:29;"
        "id:6;value:29;"
        "id:7;value:29;"
        "id:8;value:29;"
        "id:9;value:29;",
        ss.str());
}
