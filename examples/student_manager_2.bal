# BA STUDENT MANAGER 2.0
# Native desktop mode uses SQLite for persistent student records.
# Browser mode currently generates a responsive preview; browser-to-BAL callbacks
# and shared SQLite access are not yet supported by the BAL GUI runtime.

let db = sql_open("sqlite", "student_manager.db")
sql_exec(db, "CREATE TABLE IF NOT EXISTS students (id TEXT PRIMARY KEY, name TEXT NOT NULL, course TEXT NOT NULL, level TEXT NOT NULL, created_at TEXT DEFAULT CURRENT_TIMESTAMP)")

let id_field = 0
let name_field = 0
let course_field = 0
let level_field = 0
let mode = ""

function sql_text(value) {
    return replace(value, "'", "''")
}

function add_student() {
    let sid = trim(gui_value(id_field))
    let sname = trim(gui_value(name_field))
    let scourse = trim(gui_value(course_field))
    let slevel = trim(gui_value(level_field))

    if length(sid) == 0 {
        show("Student ID is required.")
        return
    }
    if length(sname) == 0 {
        show("Full name is required.")
        return
    }
    if length(scourse) == 0 {
        show("Course / Department is required.")
        return
    }
    if length(slevel) == 0 {
        show("Academic level is required.")
        return
    }

    let query = "INSERT INTO students (id, name, course, level) VALUES ('" + sql_text(sid) + "', '" + sql_text(sname) + "', '" + sql_text(scourse) + "', '" + sql_text(slevel) + "')"
    sql_exec(db, query)
    show("Student saved: " + sid + " — " + sname)
}

function list_students() {
    let rows = sql_query(db, "SELECT id, name, course, level FROM students ORDER BY name COLLATE NOCASE")
    show("===== REGISTERED STUDENTS (" + to_string(length(rows)) + ") =====")
    for row in rows {
        show(get(row, "id") + " | " + get(row, "name") + " | " + get(row, "course") + " | " + get(row, "level"))
    }
    if length(rows) == 0 {
        show("No student records found.")
    }
}

function search_student() {
    let sid = trim(gui_value(id_field))
    if length(sid) == 0 {
        show("Enter a student ID in the Student ID field first.")
        return
    }
    let rows = sql_query(db, "SELECT id, name, course, level FROM students WHERE id = '" + sql_text(sid) + "'")
    if length(rows) == 0 {
        show("No student found with ID: " + sid)
    } else {
        let row = rows[0]
        show("STUDENT FOUND")
        show("ID: " + get(row, "id"))
        show("Name: " + get(row, "name"))
        show("Course: " + get(row, "course"))
        show("Level: " + get(row, "level"))
    }
}

function update_student() {
    let sid = trim(gui_value(id_field))
    let sname = trim(gui_value(name_field))
    let scourse = trim(gui_value(course_field))
    let slevel = trim(gui_value(level_field))
    if length(sid) == 0 {
        show("Student ID is required for an update.")
        return
    }
    if length(sname) == 0 {
        show("Full name is required for an update.")
        return
    }
    if length(scourse) == 0 {
        show("Course / Department is required for an update.")
        return
    }
    if length(slevel) == 0 {
        show("Academic level is required for an update.")
        return
    }
    sql_exec(db, "UPDATE students SET name = '" + sql_text(sname) + "', course = '" + sql_text(scourse) + "', level = '" + sql_text(slevel) + "' WHERE id = '" + sql_text(sid) + "'")
    show("Update submitted for student: " + sid + ". Use List Students to verify.")
}

function delete_student() {
    let sid = trim(gui_value(id_field))
    if length(sid) == 0 {
        show("Enter a student ID in the Student ID field first.")
        return
    }
    sql_exec(db, "DELETE FROM students WHERE id = '" + sql_text(sid) + "'")
    show("Delete submitted for student: " + sid + ". Use Search Student to verify.")
}

show("======================================")
show("       BA STUDENT MANAGER 2.0")
show("       Powered by BA LANGUAGE")
show("======================================")
show("Database: student_manager.db")

mode = lower(trim(input("Choose interface (desktop/browser): ")))
if mode == "desktop" {
    gui_window("BA STUDENT MANAGER 2.0", 980, 680)
    gui_style("#f4f7fb", "#172033", "#3157d5")
    gui_layout(2)
    gui_label("BA STUDENT MANAGER 2.0")
    gui_text("Student records • SQLite database • Built with BAL")
    id_field = gui_input("Student ID", "")
    name_field = gui_input("Full name", "")
    course_field = gui_input("Course / Department", "")
    level_field = gui_input("Academic level", "100")
    gui_button("Add Student")
    gui_on_click("Add Student", add_student)
    gui_button("List Students")
    gui_on_click("List Students", list_students)
    gui_button("Search Student")
    gui_on_click("Search Student", search_student)
    gui_button("Update Student")
    gui_on_click("Update Student", update_student)
    gui_button("Delete Student")
    gui_on_click("Delete Student", delete_student)
    gui_text("Tip: enter a student ID, then use Search, Update or Delete.")
    gui_show("desktop")
    show("Last GUI event: " + gui_event())
} else {
    if mode == "browser" {
        gui_window("BA STUDENT MANAGER 2.0", 980, 680)
        gui_style("#f4f7fb", "#172033", "#3157d5")
        gui_layout(2)
        gui_label("BA STUDENT MANAGER 2.0")
        gui_text("Student records • Browser preview • Built with BAL")
        id_field = gui_input("Student ID", "")
        name_field = gui_input("Full name", "")
        course_field = gui_input("Course / Department", "")
        level_field = gui_input("Academic level", "100")
        gui_button("Add Student")
        gui_on_click("Add Student", add_student)
        gui_button("List Students")
        gui_on_click("List Students", list_students)
        gui_button("Search Student")
        gui_on_click("Search Student", search_student)
        gui_button("Update Student")
        gui_on_click("Update Student", update_student)
        gui_button("Delete Student")
        gui_on_click("Delete Student", delete_student)
        gui_text("Browser preview only: actions are not connected to the BAL process yet.")
        gui_show("browser", "student-manager-2.html")
        show("Browser preview written to student-manager-2.html")
    } else {
        show("Unknown interface. Run again and enter desktop or browser.")
    }
}

sql_close(db)
