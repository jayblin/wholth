-- wholth_exec_stmt_Task_SELECT
-- limit
-- ?1;INT;
-- page zero-based
-- ?2;INT;
-- locale id
-- ?3;INT;
-- title
-- ?4;TEXT;
-- food_id
-- ?5;INT;
WITH
top_nutrients(value, recipe_id, position) AS NOT MATERIALIZED (
    SELECT
        fn.value || ' ' || COALESCE(n.unit, ''),
        fn.food_id,
        n.position
    FROM food_nutrient fn
    LEFT JOIN nutrient n
        ON n.id = fn.nutrient_id
    ORDER BY n.position ASC
),
text_search AS (
    SELECT
        fl.food_id      AS food_id
        -- fl.title        AS title
        -- fl_fts5.rowid   AS rowid
    FROM food_localisation fl
        -- ON fl.food_id = f.id
    INNER JOIN food_localisation_fts5 fl_fts5
        ON fl_fts5.rowid = fl.fl_fts5_rowid
    -- {{title}}:(some_title)
    -- WHERE food_localisation_fts5 MATCH '{title} : (raw* OR appl*)'
    -- WHERE food_localisation_fts5 MATCH '{title} : (слив* масло*)'
    -- WHERE food_localisation_fts5 MATCH '{title} : NEAR(raw* apple*, 10)'
    WHERE food_localisation_fts5 MATCH ?4
),
accumulated_list AS (
    SELECT
        f.id AS id,
        fl_fts5.title AS title,
        seconds_to_readable_time(rs.seconds) AS prepartion_time,
        COALESCE(tp.value, '[N/A]') AS top_nutrient,
        CASE WHEN fl.locale_id <> ?3
            THEN NULL
            ELSE fl.locale_id
        END AS locale_id,
        f.created_at AS created_at,
        -- fl_fts5.description AS description
        COALESCE(rs.ingredients_mass, 0) AS ingredients_mass,
        rank
    FROM food f
    LEFT JOIN recipe_step rs
        ON rs.recipe_id = f.id
    INNER JOIN food_localisation fl
        ON fl.food_id = f.id
    INNER JOIN food_localisation_fts5 fl_fts5
        ON fl_fts5.rowid = fl.fl_fts5_rowid
    LEFT JOIN top_nutrients tp
        ON tp.recipe_id = f.id
            AND tp.position = 10
    -- LEFT JOIN food_localisation_fts5 text_search
    --     ON fl_fts5.rowid = text_search.rowid AND text_search MATCH ?4
    WHERE
        CASE
            WHEN ?4 IS NOT NULL THEN f.id IN (SELECT food_id FROM text_search)
            WHEN ?5 IS NOT NULL THEN f.id = ?5
        END
        -- (?4 IS NULL OR (?4 IS NOT NULL AND food_localisation_fts5 MATCH ?4))
        -- AND (?
        -- (?5 IS NULL OR f.id = ?5)
        -- AND (?4 IS NULL OR food_localisation_fts5 MATCH ?4)
        -- AND (?4 IS NULL OR food_localisation_fts5 MATCH ?4)
        -- AND (?4 IS NULL OR food_localisation_fts5 MATCH ?4)
        -- ?4 IS NULL OR (?4 IS NOT NULL AND food_localisation_fts5 MATCH ?4)
        -- ?4 IS NULL OR (?4 IS NOT NULL)
        -- food_localisation_fts5 MATCH ?4 OR WHEN ?5 IS NOT NULL
),
partitioned_list AS (
    SELECT
        al.*,
        row_number() OVER (
            PARTITION BY al.id
            ORDER BY al.locale_id ASC NULLS LAST
        ) AS rn
    FROM accumulated_list al
),
the_list AS (
    SELECT id, title, prepartion_time, top_nutrient, ingredients_mass
    FROM partitioned_list
    WHERE rn = 1
    ORDER by rank
)
SELECT COUNT(the_list.id), NULL, NULL, NULL, NULL FROM the_list
UNION ALL
SELECT * FROM (
    SELECT *
    FROM the_list
    LIMIT ?1
    OFFSET ?2 * ?1
)
