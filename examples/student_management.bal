# BA LANGUAGE - Student Management System
# First complete console application.
# Records are kept in memory for this program run.

show("================================")
show("     BA STUDENT MANAGEMENT")
show("================================")

let students = map()
let choice = ""
let student_id = ""
let student_name = ""
let student_course = ""
let student_level = ""
let student_record = map()
let student_ids = []
let current_id = ""
let current_record = map()
let field_choice = ""

while choice != "0" {
    show("")
    show("1. Add student")
    show("2. List students")
    show("3. Search student")
    show("4. Update student")
    show("5. Delete student")
    show("0. Exit")

    choice = trim(input("Select an option: "))

    switch choice {
        case "1":
            student_id = trim(input("Student ID: "))
            if student_id == "" {
                show("Student ID cannot be empty.")
            } else {
                if has_key(students, student_id) {
                    show("A student with that ID already exists.")
                } else {
                    student_name = trim(input("Full name: "))
                    student_course = trim(input("Course/Department: "))
                    student_level = trim(input("Level: "))

                    if student_name == "" {
                        show("Name cannot be empty. Student was not added.")
                    } else {
                        student_record = map()
                        set(student_record, "id", student_id)
                        set(student_record, "name", student_name)
                        set(student_record, "course", student_course)
                        set(student_record, "level", student_level)
                        set(student_record, "status", "ACTIVE")
                        set(students, student_id, student_record)
                        show("Student added successfully.")
                    }
                }
            }

        case "2":
            student_ids = keys(students)
            if length(student_ids) == 0 {
                show("No students have been registered.")
            } else {
                show("--- STUDENT RECORDS ---")
                for current_id in student_ids {
                    current_record = get(students, current_id)
                    if get(current_record, "status") == "ACTIVE" {
                        show(current_record)
                    }
                }
            }

        case "3":
            student_id = trim(input("Enter student ID to search: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == "ACTIVE" {
                    show("Student found:")
                    show(student_record)
                } else {
                    show("This student record has been deleted.")
                }
            } else {
                show("Student not found.")
            }

        case "4":
            student_id = trim(input("Enter student ID to update: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == "ACTIVE" {
                    show("1. Update name")
                    show("2. Update course/department")
                    show("3. Update level")
                    field_choice = trim(input("Choose a field: "))

                    if field_choice == "1" {
                        student_name = trim(input("New full name: "))
                        if student_name != "" {
                            set(student_record, "name", student_name)
                            show("Student name updated.")
                        } else {
                            show("Name cannot be empty.")
                        }
                    } else {
                        if field_choice == "2" {
                            student_course = trim(input("New course/department: "))
                            if student_course != "" {
                                set(student_record, "course", student_course)
                                show("Course updated.")
                            } else {
                                show("Course cannot be empty.")
                            }
                        } else {
                            if field_choice == "3" {
                                student_level = trim(input("New level: "))
                                if student_level != "" {
                                    set(student_record, "level", student_level)
                                    show("Level updated.")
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

        case "5":
            student_id = trim(input("Enter student ID to delete: "))
            if has_key(students, student_id) {
                student_record = get(students, student_id)
                if get(student_record, "status") == "ACTIVE" {
                    set(student_record, "status", "DELETED")
                    show("Student record deleted.")
                } else {
                    show("Student is already deleted.")
                }
            } else {
                show("Student not found.")
            }

        default:
            if choice != "0" {
                show("Invalid option. Please choose 0 to 5.")
            }
    }
}

show("Student Management System closed.")
