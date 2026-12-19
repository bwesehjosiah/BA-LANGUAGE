# BA LANGUAGE - Student Management System
# First complete console application.
# Student records are saved in students.db in the current working directory.

show("================================")
show("     BA STUDENT MANAGEMENT")
show("================================")

let students = map()
let choice = -1
let student_id = ""
let student_name = ""
let student_course = ""
let student_level = ""
let student_record = map()
let student_ids = []
let current_id = ""
let current_record = map()
let field_choice = 0
let database_text = ""
let database_rows = []
let database_fields = []
let database_row = ""
let database_id = ""
let database_record = map()
let database_status = 0

# Load saved student records. A missing database is a normal first-run case.
if file_exists("students.db") {
    database_text = read_file("students.db")
}

if length(database_text) > 0 {
    database_rows = split(database_text, "~")
    for database_row in database_rows {
        if length(database_row) > 0 {
            database_fields = split(database_row, "|")
            if length(database_fields) == 5 {
                database_id = database_fields[0]
                database_record = map()
                set(database_record, "id", database_id)
                set(database_record, "name", database_fields[1])
                set(database_record, "course", database_fields[2])
                set(database_record, "level", database_fields[3])
                database_status = to_number(database_fields[4])
                set(database_record, "status", database_status)
                set(students, database_id, database_record)
            }
        }
    }
}

# Save all records in students.db. The current runtime read_file() limit is 511 bytes.
# Pipe and tilde are reserved separators and are rejected in student fields.
function student_fields_are_safe(id, name, course, level) {
    if contains(id, "|") {
        return 0
    }
    if contains(id, "~") {
        return 0
    }
    if contains(name, "|") {
        return 0
    }
    if contains(name, "~") {
        return 0
    }
    if contains(course, "|") {
        return 0
    }
    if contains(course, "~") {
        return 0
    }
    if contains(level, "|") {
        return 0
    }
    if contains(level, "~") {
        return 0
    }
    return 1
}

function save_students() {
    let save_ids = keys(students)
    let save_id = ""
    let save_record = map()
    let save_row = ""
    let save_size = 0
    for save_id in save_ids {
        save_record = get(students, save_id)
        save_row = join([get(save_record, "id"), get(save_record, "name"), get(save_record, "course"), get(save_record, "level"), get(save_record, "status")], "|")
        save_size = save_size + length(save_row) + 1
    }
    if save_size > 500 {
        show("Storage limit reached (500 characters). Save cancelled.")
        return 0
    }
    write_file("students.db", "")
    for save_id in save_ids {
        save_record = get(students, save_id)
        save_row = join([get(save_record, "id"), get(save_record, "name"), get(save_record, "course"), get(save_record, "level"), get(save_record, "status")], "|")
        append_file("students.db", save_row)
        append_file("students.db", "~")
    }
    return 1
}

while choice != 0 {
    show("")
    show("1. Add student")
    show("2. List students")
    show("3. Search student")
    show("4. Update student")
    show("5. Delete student")
    show("0. Exit")

    choice = to_number(input("Select an option: "))

    switch choice {
        case 1:
            student_id = trim(input("Student ID: "))
            if length(student_id) == 0 {
                show("Student ID cannot be empty.")
            } else {
                if has_key(students, student_id) {
                    show("A student with that ID already exists.")
                } else {
                    student_name = trim(input("Full name: "))
                    student_course = trim(input("Course/Department: "))
                    student_level = trim(input("Level: "))

                    if length(student_name) == 0 {
                        show("Name cannot be empty. Student was not added.")
                    } else {
                        if student_fields_are_safe(student_id, student_name, student_course, student_level) == 0 {
                            show("The | and ~ characters are reserved in student fields.")
                        } else {
                        student_record = map()
                        set(student_record, "id", student_id)
                        set(student_record, "name", student_name)
                        set(student_record, "course", student_course)
                        set(student_record, "level", student_level)
                        set(student_record, "status", 1)
                        set(students, student_id, student_record)
                        if save_students() {
                            show("Student added successfully.")
                        }
                    }
                    }
                }
            }

        case 2:
            student_ids = keys(students)
            if length(student_ids) == 0 {
                show("No students have been registered.")
            } else {
                show("--- STUDENT RECORDS ---")
                for current_id in student_ids {
                    current_record = get(students, current_id)
                    if get(current_record, "status") == 1 {
                        show(current_record)
                    }
                }
            }

        case 3:
            student_id = trim(input("Enter student ID to search: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == 1 {
                    show("Student found:")
                    show(student_record)
                } else {
                    show("This student record has been deleted.")
                }
            } else {
                show("Student not found.")
            }

        case 4:
            student_id = trim(input("Enter student ID to update: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == 1 {
                    show("1. Update name")
                    show("2. Update course/department")
                    show("3. Update level")
                    field_choice = to_number(trim(input("Choose a field: ")))

                    if field_choice == 1 {
                        student_name = trim(input("New full name: "))
                        if length(student_name) > 0 {
                            if student_fields_are_safe(student_id, student_name, get(student_record, "course"), get(student_record, "level")) == 1 {
                                set(student_record, "name", student_name)
                                if save_students() {
                                    show("Student name updated.")
                                }
                            } else {
                                show("The | and ~ characters are reserved in student fields.")
                            }
                        } else {
                            show("Name cannot be empty.")
                        }
                    } else {
                        if field_choice == 2 {
                            student_course = trim(input("New course/department: "))
                            if length(student_course) > 0 {
                                if student_fields_are_safe(student_id, get(student_record, "name"), student_course, get(student_record, "level")) == 1 {
                                    set(student_record, "course", student_course)
                                    if save_students() {
                                        show("Course updated.")
                                    }
                                } else {
                                    show("The | and ~ characters are reserved in student fields.")
                                }
                            } else {
                                show("Course cannot be empty.")
                            }
                        } else {
                            if field_choice == 3 {
                                student_level = trim(input("New level: "))
                                if length(student_level) > 0 {
                                    if student_fields_are_safe(student_id, get(student_record, "name"), get(student_record, "course"), student_level) == 1 {
                                        set(student_record, "level", student_level)
                                        if save_students() {
                                            show("Level updated.")
                                        }
                                    } else {
                                        show("The | and ~ characters are reserved in student fields.")
                                    }
                                } else {
                                    show("Level cannot be empty.")
                                }
                            } else {
                                show("Invalid field selection.")
                            }
                        }
                    }
                } else {
                    show("Cannot update a deleted student.")
                }
            } else {
                show("Student not found.")
            }

        case 5:
            student_id = trim(input("Enter student ID to delete: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == 1 {
                    set(student_record, "status", 0)
                    if save_students() {
                        show("Student record deleted.")
                    }
                } else {
                    show("Student is already deleted.")
                }
            } else {
                show("Student not found.")
            }

        default:
            if choice != 0 {
                show("Invalid option. Please choose 0 to 5.")
            }
    }
}

show("Student Management System closed.")
