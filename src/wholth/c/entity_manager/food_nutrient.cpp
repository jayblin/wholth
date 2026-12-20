
#include "db/db.hpp"
#include "sqlw/forward.hpp"
#include "sqlw/statement.hpp"
#include "sqlw/transaction.hpp"
#include "sqlw/utils.hpp"
#include "wholth/c/forward.h"
#include "wholth/c/internal.hpp"
#include "wholth/entity_manager/food.hpp"
#include "wholth/entity_manager/nutrient.hpp"
#include "wholth/utils/is_valid_id.hpp"
#include "wholth/utils/to_string_view.hpp"
#include "wholth/c/entity_manager/food_nutrient.h"
#include <cassert>

using wholth::c::internal::ec_to_error;
using wholth::utils::is_valid_id;
using wholth::utils::to_string_view;

static_assert(nullptr == (void*)NULL);

extern "C" wholth_Error wholth_em_food_nutrient_upsert(
    const wholth_Food* food,
    const wholth_Nutrient* nutrient,
    wholth_Buffer* const buffer)
{
    if (nullptr == buffer)
    {
        return wholth::c::internal::bad_buffer_error();
    }

    if (nullptr == food)
    {
        return ec_to_error(
            wholth::entity_manager::food::Code::FOOD_NULL, buffer);
    }

    if (nullptr == nutrient)
    {
        return ec_to_error(
            wholth::entity_manager::nutrient::Code::NUTRIENT_NULL, buffer);
    }

    const auto food_id = to_string_view(food->id);

    if (!is_valid_id(food_id))
    {
        return ec_to_error(
            wholth::entity_manager::food::Code::FOOD_INVALID_ID, buffer);
    }

    const auto n_id = to_string_view(nutrient->id);

    if (!is_valid_id(n_id))
    {
        return ec_to_error(
            wholth::entity_manager::nutrient::Code::NUTRIENT_INVALID_ID,
            buffer);
    }

    const auto value = to_string_view(nutrient->value);

    if (value.empty() || !sqlw::utils::is_numeric(value))
    {
        return ec_to_error(
            wholth::entity_manager::nutrient::Code::NUTRIENT_INVALID_VALUE,
            buffer);
    }

    const auto ec = sqlw::Transaction{&db::connection()}(
        "INSERT INTO food_nutrient (food_id, nutrient_id, value) "
        "VALUES (?1, ?2, ?3) "
        "ON CONFLICT(food_id, nutrient_id) DO UPDATE SET value=?3",
        std::array<sqlw::statement::internal::bindable_t, 3>{{
            {food_id, sqlw::Type::SQL_INT},
            {n_id, sqlw::Type::SQL_INT},
            {value, sqlw::Type::SQL_DOUBLE},
        }});

    if (sqlw::status::Condition::OK != ec)
    {
        return ec_to_error(ec, buffer);
    }

    return wholth_Error_OK;
}
