#include "assert.hpp"
#include "db/db.hpp"
#include "fmt/core.h"
#include "helpers.hpp"
#include "sqlw/connection.hpp"
#include "sqlw/statement.hpp"
#include "wholth/c/app.h"
#include "wholth/c/entity_manager/food.h"
#include "wholth/c/entity/food.h"
#include "wholth/entity_manager/food.hpp"
#include <unistd.h>

static_assert(nullptr == (void*)NULL);

using bind_t = sqlw::Statement::bindable_t;

class Test_wholth_em_food_insert : public ApplicationAwareTest
{
};

static std::string find_kale(sqlw::Connection& con)
{
    std::string kale_count = "";
    astmt(
        con,
        "SELECT COUNT(id) FROM food f "
        "INNER JOIN food_localisation fl "
        "ON fl.food_id = f.id AND fl.locale_id = 1 "
        "INNER JOIN food_localisation_fts5 fl_fts5 "
        "ON fl.fl_fts5_rowid = fl_fts5.rowid "
        "WHERE food_localisation_fts5 MATCH '{title}:kale'",
        [&](auto e) { kale_count = e.column_value; });

    return kale_count;
}

TEST_F(Test_wholth_em_food_insert, when_good_case)
{
    struct Case
    {
        std::string_view title;
        std::string_view title_expected;
        std::string_view calibrated_mass;
        std::string_view calibrated_mass_expected;
    };
    std::vector<Case> cases{{
        {
            .title = " Tomator   ",
            .title_expected = "Tomator",
        },
        {
            .title = " Tomator-22   ",
            .title_expected = "Tomator-22",
        },
        {
            .title = "B 23 (tasty)",
            .title_expected = "B 23 (tasty)",
        },
        {
            .title = "\tB\n24\f(\rtasty\v)\n\t",
            .title_expected = "B 24 ( tasty )",
        },
        {
            .title = " Tomator-3   ",
            .title_expected = "Tomator-3",
            .calibrated_mass = "",
            .calibrated_mass_expected = "",
        },
        {
            .title = " Tomator-4   ",
            .title_expected = "Tomator-4",
            .calibrated_mass = "44.3",
            .calibrated_mass_expected = "44.3",
        },
    }};

    for (const auto& _case : cases)
    {
        auto&       con = db::connection();
        wholth_Food food = wholth_entity_food_init();
        food.id = wtsv("22");
        food.title = wtsv(_case.title);
        food.description = wtsv("A red thing");

        if (!_case.calibrated_mass.empty())
        {
            food.calibrated_mass = wtsv(_case.calibrated_mass);
        }

        auto buff = wholth_buffer_ring_pool_element();
        auto err = wholth_em_food_insert(&food, wtsv("2"), buff);

        ASSERT_ERR_OK2(err, "#A");

        std::error_code ec = wholth::entity_manager::food::Code(err.code);
        ASSERT_TRUE(wholth::entity_manager::food::Code::OK == ec) << ec;
        ASSERT_STRNE2("22", wfsv(food.id));

        sqlw::Statement stmt{&db::connection()};
        std::string     id{"bogus"};

        ASSERT_STMT_OK(
            con,
            fmt::format("SELECT id FROM food WHERE id = {}", wfsv(food.id)),
            [&](auto e) { id = e.column_value; });
        ASSERT_STREQ3(wfsv(food.id), id);

        std::string cur_title{"bogus"};
        std::string cur_calibrated_mass{"bogus"};
        std::string cur_description{"bogus"};
        ASSERT_STMT_OK(
            con,
            fmt::format(
                "SELECT title, description, calibrated_mass "
                "FROM food_localisation "
                "INNER JOIN food_localisation_fts5 fl_fts5 "
                " ON fl_fts5.rowid = fl_fts5_rowid "
                "INNER JOIN food f ON f.id = food_id "
                "WHERE food_id = {} AND locale_id = 2",
                wfsv(food.id)),
            [&](auto e) {
                if (e.column_name == "title")
                {
                    cur_title = e.column_value;
                }
                else if (e.column_name == "calibrated_mass")
                {
                    cur_calibrated_mass = e.column_value;
                }
                else
                {
                    cur_description = e.column_value;
                }
            });

        ASSERT_STREQ3(_case.title_expected, cur_title);
        ASSERT_STREQ3(
            _case.calibrated_mass_expected.empty()
                ? ""
                : _case.calibrated_mass_expected,
            cur_calibrated_mass);
        // ASSERT_STREQ3(_case.calibrated_mass_expected, cur_calibrated_mass);
        ASSERT_STREQ2("A red thing", cur_description);
    }
}

TEST_F(Test_wholth_em_food_insert, when_duplicate)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    auto kale_count = find_kale(con);
    ASSERT_STRNEQ2("", kale_count) << "Kale should be in database!";

    wholth_Food food = wholth_entity_food_init();
    food.title = wtsv(" Kale   ");
    food.description = wtsv("A red thing");

    auto buff = wholth_buffer_ring_pool_element();
    auto err = wholth_em_food_insert(&food, wtsv("1"), buff);

    ASSERT_ERR_NOK2(err, "#A");

    ec = wholth::entity_manager::food::Code(err.code);
    ASSERT_TRUE(wholth::entity_manager::food::Code::OK != ec) << ec;

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count == original_count)
        << "Count of foods changed, but food's a duplicate, you dummy!";
}

TEST_F(Test_wholth_em_food_insert, when_duplicate_in_different_locale)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    auto kale_count = find_kale(con);
    ASSERT_STRNEQ2("", kale_count) << "Kale should be in database!";

    wholth_Food food = wholth_entity_food_init();
    food.title = wtsv(" Kale   ");
    food.description = wtsv("A red thing");

    auto buff = wholth_buffer_ring_pool_element();
    auto err = wholth_em_food_insert(&food, wtsv("2"), buff);

    ASSERT_ERR_OK2(err, "#A");

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count != original_count);
}

TEST_F(Test_wholth_em_food_insert, when_food_is_nullptr)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    auto kale_count = find_kale(con);
    ASSERT_STRNEQ2("", kale_count) << "Kale should be in database!";

    // wholth_FoodDetails deets{
    //     .description = wtsv("A red thing"),
    // };

    // auto err = wholth_em_insert_food(NULL, &deets);
    auto buff = wholth_buffer_ring_pool_element();
    auto err = wholth_em_food_insert(NULL, wtsv("1"), buff);

    ASSERT_NE(wholth_Error_OK.code, err.code) << err.code << wfsv(err.message);
    ASSERT_NE(wholth_Error_OK.message.size, err.message.size)
        << err.code << wfsv(err.message);
    ec = wholth::entity_manager::food::Code(err.code);
    ASSERT_TRUE(wholth::entity_manager::food::Code::OK != ec) << ec;
    ASSERT_TRUE(wholth::entity_manager::food::Code::FOOD_NULL == ec) << ec;

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count == original_count)
        << "Count of foods changed, but food's a duplicate, you dummy!";
}

TEST_F(Test_wholth_em_food_insert, when_title_is_null)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    wholth_Food food = wholth_entity_food_init();
    food.description = wtsv("A red thing");

    auto buff = wholth_buffer_ring_pool_element();
    auto err = wholth_em_food_insert(&food, wtsv("1"), buff);

    ASSERT_ERR_NOK2(err, "#A");

    ec = wholth::entity_manager::food::Code(err.code);
    ASSERT_TRUE(wholth::entity_manager::food::Code::OK != ec) << ec;
    ASSERT_TRUE(wholth::entity_manager::food::Code::FOOD_NULL_TITLE == ec)
        << ec;

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count == original_count)
        << "Count of foods changed, but food's a duplicate, you dummy!";
}

TEST_F(Test_wholth_em_food_insert, when_title_is_bad)
{
    auto& con = db::connection();

    std::vector<std::string_view> titles{{
        "        ",
        "",
        " \r\n\f\t\v",
    }};
    for (const auto title : titles)
    {
        std::string     original_count;
        std::error_code ec;
        ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
            original_count = e.column_value;
        });
        ASSERT_TRUE(original_count.size() > 0)
            << "Couldn't get count of foods, so something's wrong!";

        wholth_Food food = wholth_entity_food_init();
        food.title = wtsv(title);
        food.description = wtsv("A red thing");

        auto buff = wholth_buffer_ring_pool_element();
        auto err = wholth_em_food_insert(&food, wtsv("1"), buff);

        ASSERT_ERR_NOK2(err, "#A");

        ec = wholth::entity_manager::food::Code(err.code);
        ASSERT_TRUE(wholth::entity_manager::food::Code::OK != ec) << ec;
        ASSERT_TRUE(wholth::entity_manager::food::Code::FOOD_NULL_TITLE == ec)
            << ec;

        std::string new_count;
        ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
            new_count = e.column_value;
        });
        ASSERT_TRUE(new_count.size() > 0)
            << "Couldn't get new count of foods, so something's wrong!";
        ASSERT_TRUE(new_count == original_count)
            << "Count of foods changed, but food's a duplicate, you dummy!";
    }
}

TEST_F(Test_wholth_em_food_insert, when_description_is_null)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    wholth_Food food = wholth_entity_food_init();
    food.title = wtsv("Baboraha");

    auto buff = wholth_buffer_ring_pool_element();
    auto err = wholth_em_food_insert(&food, wtsv("1"), buff);

    ASSERT_ERR_OK2(err, "#A");

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count != original_count);

    std::string title{"bogus"};
    std::string description{"bogus"};
    ASSERT_STMT_OK(
        con,
        fmt::format(
            "SELECT title, description "
            "FROM food_localisation "
            "INNER JOIN food_localisation_fts5 fl_fts5 "
            " ON fl_fts5.rowid = fl_fts5_rowid "
            "WHERE food_id = {} AND locale_id = 1",
            wfsv(food.id)),
        [&](auto e) {
            if (e.column_name == "title")
            {
                title = e.column_value;
            }
            else
            {
                description = e.column_value;
            }
        });
    ASSERT_STREQ2("Baboraha", title)
        << "title should be trimmed and lowercased";
    ASSERT_STREQ2("", description)
        << "description should not be set if not provided by user";
}

TEST_F(Test_wholth_em_food_insert, when_null_buffer)
{
    auto& con = db::connection();

    std::string     original_count;
    std::error_code ec;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        original_count = e.column_value;
    });
    ASSERT_TRUE(original_count.size() > 0)
        << "Couldn't get count of foods, so something's wrong!";

    auto kale_count = find_kale(con);
    ASSERT_STRNEQ2("", kale_count) << "Kale should be in database!";

    // wholth_Food food{
    //     .title = wtsv("Kale"),
    // };
    wholth_Food food = wholth_entity_food_init();
    food.title = wtsv("Kale");
    food.description = wtsv("A red thing");

    // wholth_FoodDetails deets{
    //     .description = wtsv("A red thing"),
    // };

    // auto err = wholth_em_insert_food(&food, &deets);
    // auto buff = wholth_buffer_create();
    auto err = wholth_em_food_insert(&food, wtsv("1"), nullptr);

    ASSERT_ERR_NOK2(err, "#A");
    ec = wholth::entity_manager::food::Code(err.code);
    ASSERT_TRUE(wholth::entity_manager::food::Code::OK != ec) << ec;

    std::string new_count;
    ASSERT_STMT_OK(con, "SELECT COUNT(id) FROM food", [&](auto e) {
        new_count = e.column_value;
    });
    ASSERT_TRUE(new_count.size() > 0)
        << "Couldn't get new count of foods, so something's wrong!";
    ASSERT_TRUE(new_count == original_count)
        << "Count of foods changed, but food's a duplicate, you dummy!";
}
