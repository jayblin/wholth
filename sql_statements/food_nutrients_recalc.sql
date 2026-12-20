-- wholth_exec_stmt_Task_UPDATE
CREATE TEMP TABLE IF NOT EXISTS _vars(food_id INTEGER) STRICT;
-- ?1;INT;is_valid_id;Идентификатор еды не валиден!
INSERT INTO _vars VALUES (?1);
DELETE FROM food_nutrient
WHERE
    food_id = (SELECT food_id FROM _vars LIMIT 1)
    AND 0 != (
        SELECT
            COUNT(rsf.id)
        FROM recipe_step rs
        INNER JOIN recipe_step_food rsf
            ON rsf.recipe_step_id = rs.id
        WHERE rs.recipe_id = (SELECT food_id FROM _vars LIMIT 1)
    );
WITH RECURSIVE
    cte AS (
        SELECT
            n.id                AS nutrient_id,
            fn.value            AS nutrient_value,
            fn.food_id          AS ingredient_id,
            n.position          AS nutrient_pos,
            rs.recipe_id        AS recipe_id,
            rsf.canonical_mass  AS canonical_mass,
            1                   AS lvl
        FROM recipe_step_food rsf
        INNER JOIN food_nutrient fn
            ON rsf.food_id = fn.food_id
        INNER JOIN recipe_step rs
            ON rs.id = rsf.recipe_step_id
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE
            rs.recipe_id = (SELECT food_id FROM _vars LIMIT 1)
            AND n.position BETWEEN 10 AND 60
        UNION ALL
        SELECT
            n.id                AS nutrient_id,
            fn.value            AS nutrient_value,
            rsf.food_id         AS ingredient_id,
            n.position          AS nutrient_pos,
            rs.recipe_id        AS recipe_id,
            rsf.canonical_mass  AS canonical_mass,
            cte.lvl + 1         AS lvl
        FROM cte
        INNER JOIN recipe_step rs
            ON rs.recipe_id = cte.ingredient_id
        INNER JOIN recipe_step_food rsf
            ON rsf.recipe_step_id = rs.id
        INNER JOIN food_nutrient fn
            ON fn.food_id = rsf.food_id
        INNER JOIN nutrient n
            ON n.id = fn.nutrient_id
        WHERE
            n.position BETWEEN 10 AND 60
    ),
grouped_nutrients as (
    SELECT
        nutrient_id,
        SUM(nutrient_value * canonical_mass)
            / COALESCE(f.calibrated_mass, SUM(canonical_mass)) AS value_sum,
        COUNT(nutrient_id) AS value_count,
        COUNT(DISTINCT ingredient_id) AS ingredient_cnt,
        recipe_id
    FROM cte
    LEFT JOIN food f
        ON f.id = cte.recipe_id
    WHERE
        cte.lvl = 1
    GROUP by nutrient_id
),
max_ingredient_count as (
    SELECT
        MAX(ingredient_cnt) AS val
    FROM grouped_nutrients
)
INSERT OR REPLACE INTO food_nutrient (food_id, nutrient_id, value)
SELECT
    recipe_id,
    nutrient_id,
    value_sum
FROM grouped_nutrients, max_ingredient_count
WHERE max_ingredient_count.val = grouped_nutrients.ingredient_cnt
RETURNING 
    food_id,
    nutrient_id,
    value
