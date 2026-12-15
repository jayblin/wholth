#include "wholth/c/entity/food.h"
#include "db/db.hpp"
#include "sqlw/forward.hpp"
#include "sqlw/statement.hpp"
#include "sqlw/transaction.hpp"
#include "wholth/c/buffer.h"
#include "wholth/c/entity_manager/food.h"
#include "wholth/c/internal.hpp"
#include "wholth/entity_manager/food.hpp"
#include "wholth/error.hpp"
#include "wholth/utils.hpp"
#include "wholth/utils/is_valid_id.hpp"
#include "wholth/utils/prepend_sql_params.hpp"
#include "wholth/utils/to_string_view.hpp"
#include <algorithm>
#include <cctype>
#include <span>
#include <sstream>

using wholth::c::internal::ec_to_error;
using wholth::entity_manager::food::Code;
using wholth::utils::current_time_and_date;
using wholth::utils::is_valid_id;
using wholth::utils::to_string_view;
using bind_t = sqlw::Statement::bindable_t;

template <>
struct wholth::error::is_error_code_enum<wholth_em_food_Code> : std::true_type
{
};

static auto& g_context = wholth::c::internal::global_context();

// todo: move erro_code stuff to wholth/entity/manager/food.cpp
namespace wholth::entity_manager::food
{

struct ErrorCategory : std::error_category
{
    const char* name() const noexcept override final
    {
        return "entity_manager::food";
    }

    std::string message(int ev) const override final
    {
        using Code = wholth::entity_manager::food::Code;

        switch (static_cast<Code>(ev))
        {
        case Code::OK:
            return "no error";
        case food::Code::FOOD_INVALID_ID:
            return "INVALID_FOOD_ID";
        case food::Code::FOOD_NULL:
            return "NULL_FOOD";
        // case food::Code::NULL_DETAILS:
        //     return "NULL_DETAILS";
        case Code::FOOD_NULL_TITLE:
            return "FOOD_NULL_TITLE";
        case Code::FOOD_NULL_DESCRIPTION:
            return "FOOD_NULL_DESCRIPTION";
        }

        return "(unrecognized error)";
    }
};

const ErrorCategory error_category{};
} // namespace wholth::entity_manager::food

std::error_code wholth::entity_manager::food::make_error_code(
    wholth::entity_manager::food::Code e)
{
    return {static_cast<int>(e), wholth::entity_manager::food::error_category};
}

std::string_view trim_and_replace_ws(std::string& str)
{
    size_t trim_start = 0;
    size_t trim_end = 0;
    for (size_t i = 0; i < str.size(); i++)
    {
        const auto is_ws = std::isspace(str[i]);

        if (is_ws)
        {
            str[i] = ' ';
            if (0 == trim_end && (0 == i || (trim_start > 0)))
            {
                trim_start++;
            }
        }
        else
        {
            trim_end = i;
        }
    }

    if (trim_start >= trim_end)
    {
        return {};
    }

    return std::string_view{str.data() + trim_start, trim_end - trim_start + 1};
}

extern "C" auto wholth_em_food_insert(
    wholth_Food* const   food,
    wholth_StringView    locale_id,
    wholth_Buffer* const buffer) -> wholth_Error
{
    if (nullptr == buffer)
    {
        return wholth::c::internal::bad_buffer_error();
    }

    if (nullptr == food)
    {
        return ec_to_error(Code::FOOD_NULL, buffer);
    }

    auto _locale_id = to_string_view(locale_id);
    if (!is_valid_id(_locale_id))
    {
        return ec_to_error(wholth_em_food_Code_BAD_LOCALE_ID, buffer);
    }

    if (nullptr == food->title.data || 0 >= food->title.size)
    {
        return ec_to_error(Code::FOOD_NULL_TITLE, buffer);
    }

    std::string title_copy{food->title.data, food->title.size};
    auto        title_trimmed = trim_and_replace_ws(title_copy);

    if (title_trimmed.empty())
    {
        return ec_to_error(Code::FOOD_NULL_TITLE, buffer);
    }

    auto _calibrated_mass = to_string_view(food->calibrated_mass);

    const std::string now = current_time_and_date();

    std::string result_id;
    bind_t      bind_now{now, sqlw::Type::SQL_TEXT};
    bind_t      bind_calibrated_mass{
        _calibrated_mass,
        _calibrated_mass.empty() ? sqlw::Type::SQL_NULL
                                      : sqlw::Type::SQL_DOUBLE};
    bind_t bind_locale_id{_locale_id, sqlw::Type::SQL_INT};
    bind_t bind_title{title_trimmed, sqlw::Type::SQL_TEXT};
    bind_t bind_description{
        to_string_view(food->description),
        (nullptr == food->description.data || 0 == food->description.size)
            ? sqlw::Type::SQL_NULL
            : sqlw::Type::SQL_TEXT};

    std::error_code ec{};

    std::string match_title =
        fmt::format("{{title}}: \"{0}\"", std::get<0>(bind_title));

    std::string rowid = "";
    ec = sqlw::Statement{&db::connection()}(
        "SELECT fl_fts5.rowid "
        "FROM food_localisation_fts5 fl_fts5 "
        "INNER JOIN food_localisation fl "
        " ON fl_fts5.rowid = fl.fl_fts5_rowid "
        "    AND fl.locale_id = ?2 "
        "WHERE food_localisation_fts5 MATCH ?1",
        [&rowid](auto e) { rowid = e.column_value; },
        std::array<bind_t, 2>{
            {{match_title, sqlw::Type::SQL_TEXT}, bind_locale_id}});

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    if (!rowid.empty())
    {
        return ec_to_error(wholth_em_food_Code_DUPLICATE_ENTRY, buffer);
    }

    const std::array<bind_t, 5> params{{
        bind_now,
        bind_calibrated_mass,

        bind_title,
        bind_description,

        bind_locale_id,
    }};

    ec = sqlw::Transaction{&db::connection()}(
        R"sql(
        CREATE TEMP TABLE IF NOT EXISTS vars (id,value);

        INSERT INTO food (created_at, calibrated_mass)
            VALUES (?1, ?2);
        INSERT INTO vars VALUES ('food_id', last_insert_rowid());

        INSERT INTO food_localisation_fts5 (title, description)
            VALUES (?1, ?2);

        INSERT INTO food_localisation (food_id, locale_id, fl_fts5_rowid) 
            SELECT value, ?1, last_insert_rowid()
            FROM vars
            WHERE id = 'food_id'
        RETURNING food_id;

        DROP TABLE vars
        )sql",
        [&](auto e) { result_id = e.column_value; },
        params);

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    wholth_buffer_move_data_to(buffer, &result_id);

    food->id = wholth_buffer_view(buffer);
    // wholth_StringView{.data = result_id.data(), .size = result_id.size()};

    return wholth_Error_OK;
}

extern "C" auto wholth_em_food_update(
    const wholth_Food* const food,
    wholth_StringView        locale_id,
    wholth_Buffer* const     buffer) -> wholth_Error
{
    if (nullptr == buffer)
    {
        return wholth::c::internal::bad_buffer_error();
    }

    if (nullptr == food)
    {
        return ec_to_error(Code::FOOD_NULL, buffer);
    }

    auto _locale_id = to_string_view(locale_id);
    if (!is_valid_id(_locale_id))
    {
        return ec_to_error(wholth_em_food_Code_BAD_LOCALE_ID, buffer);
    }

    const auto food_id = to_string_view(food->id);

    if (!is_valid_id(food_id))
    {
        return wholth::c::internal::ec_to_error(Code::FOOD_INVALID_ID, buffer);
    }

    std::error_code ec;

    sqlw::Statement stmt{&db::connection()};

    std::string rowid = "";
    ec = stmt(
        "SELECT fl_fts5_rowid "
        "FROM food_localisation "
        "WHERE food_id = ?1 AND locale_id = ?2",
        [&rowid](auto e) { rowid = e.column_value; },
        std::array<bind_t, 2>{{
            {food_id, sqlw::Type::SQL_INT},
            {_locale_id, sqlw::Type::SQL_INT},
        }});

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    std::vector<bind_t> params{};

    std::string_view title_trimmed{};
    auto skip_title = nullptr == food->title.data || 0 >= food->title.size;
    std::string title_copy{};
    if (!skip_title)
    {
        title_copy = {food->title.data, food->title.size};
        title_trimmed = trim_and_replace_ws(title_copy);

        skip_title = title_trimmed.empty();
    }

    const bind_t bind_title{
        title_trimmed,
        skip_title ? sqlw::Type::SQL_NULL : sqlw::Type::SQL_TEXT};

    auto skip_description =
        nullptr == food->description.data || 0 >= food->description.size;

    const bind_t bind_description{
        to_string_view(food->description),
        skip_description ? sqlw::Type::SQL_NULL : sqlw::Type::SQL_TEXT};

    std::string_view calibrated_mass{};
    auto skip_calibrated_mass = nullptr == food->calibrated_mass.data ||
                                0 >= food->calibrated_mass.size;
    bind_t bind_calibrated_mass{calibrated_mass, sqlw::Type::SQL_NULL};
    if (!skip_calibrated_mass)
    {
        calibrated_mass = to_string_view(food->calibrated_mass);
        bind_calibrated_mass = {calibrated_mass, sqlw::Type::SQL_DOUBLE};
    }

    if (rowid.empty())
    {
        params = {{
            {food_id, sqlw::Type::SQL_INT},
            {_locale_id, sqlw::Type::SQL_INT},

            bind_title,
            bind_description,

            {food_id, sqlw::Type::SQL_INT},
            {_locale_id, sqlw::Type::SQL_INT},

            {food_id, sqlw::Type::SQL_INT},
            bind_calibrated_mass,
        }};
    }
    else
    {
        params = {{
            {food_id, sqlw::Type::SQL_INT},
            {_locale_id, sqlw::Type::SQL_INT},

            bind_title,
            bind_description,
            {rowid, sqlw::Type::SQL_INT},

            {food_id, sqlw::Type::SQL_INT},
            {_locale_id, sqlw::Type::SQL_INT},
            {rowid, sqlw::Type::SQL_INT},

            {food_id, sqlw::Type::SQL_INT},
            bind_calibrated_mass,
        }};
    }

    constexpr std::string_view sql_insert_fts5 =
        "INSERT INTO food_localisation_fts5 (title, description) "
        "   VALUES (trim(?1), ?2); ";
    constexpr std::string_view sql_update_fts5 =
        "UPDATE food_localisation_fts5 "
        " SET "
        " title = CASE WHEN ?1 IS NULL THEN title ELSE trim(?1) END, "
        " description = CASE WHEN ?2 IS NULL THEN description ELSE ?2 END "
        "WHERE rowid = ?3;";
    constexpr std::string_view sql =
        "INSERT INTO food_localisation (food_id, locale_id) "
        " VALUES (?1, ?2) "
        " ON CONFLICT (food_id, locale_id) DO UPDATE "
        " SET fl_fts5_rowid = NULL; "

        " {0} "

        "UPDATE food_localisation "
        "SET fl_fts5_rowid = {1} "
        "WHERE food_id = ?1 AND locale_id = ?2 "

        " {2} ";
    sqlw::Transaction t{&db::connection()};
    ec =
        t(fmt::format(
              sql,
              rowid.empty() ? sql_insert_fts5 : sql_update_fts5,
              rowid.empty() ? "last_insert_rowid()" : "?3",
              skip_calibrated_mass
                  ? ""
                  : "; UPDATE food SET calibrated_mass = ?2 WHERE id = ?1"),
          params);

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    return wholth_Error_OK;
}

extern "C" auto wholth_em_food_delete(
    const wholth_Food* const food,
    wholth_Buffer* const     buffer) -> wholth_Error
{
    if (nullptr == buffer)
    {
        return wholth::c::internal::bad_buffer_error();
    }

    if (nullptr == food)
    {
        return ec_to_error(Code::FOOD_NULL, buffer);
    }

    const auto id = to_string_view(food->id);

    if (!is_valid_id(id))
    {
        return wholth::c::internal::ec_to_error(Code::FOOD_INVALID_ID, buffer);
    }

    const auto ec = sqlw::Transaction{&db::connection()}(
        "DELETE FROM food WHERE id = ?1",
        std::array<sqlw::Statement::bindable_t, 1>{
            {{id, sqlw::Type::SQL_INT}}});

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    return wholth_Error_OK;
}
