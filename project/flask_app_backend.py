import sqlite3
from flask import Flask, render_template, request, redirect, url_for, session, g
from werkzeug.security import generate_password_hash, check_password_hash
import os

# --- Flask App Initialization ---
# Setting template_folder='templates' is now correct based on your setup.
app = Flask(__name__, template_folder='templates')

# IMPORTANT: Use environment variables or a config file for production!
app.config['SECRET_KEY'] = 'super_secret_key_for_task_manager' 
app.config['DATABASE'] = 'organization.db'


# --- Database Helper Functions ---

def get_db():
    """Opens a new database connection if there is none yet for the current application context."""
    db = getattr(g, '_database', None)
    if db is None:
        # Use app.config for the database path
        db = g._database = sqlite3.connect(app.config['DATABASE'])
        db.row_factory = sqlite3.Row # Allows accessing columns by name
    return db

@app.teardown_appcontext
def close_connection(exception):
    """Closes the database connection at the end of the request."""
    db = getattr(g, '_database', None)
    if db is not None:
        db.close()

def init_db():
    """Initializes the database schema."""
    with app.app_context():
        db = get_db()
        cursor = db.cursor()
        
        # 1. Users Table (for Authentication) - Password now stores HASH
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS Users (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                email TEXT UNIQUE NOT NULL,
                password TEXT NOT NULL, 
                role TEXT NOT NULL      -- 'admin' or 'faculty'
            )
        """)
        
        # 2. Organization Table (Global Setup Data)
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS Organization (
                id INTEGER PRIMARY KEY,
                org_name TEXT NOT NULL,
                num_departments INTEGER,
                num_faculties INTEGER
            )
        """)
        
        # 3. Departments Table
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS Departments (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT UNIQUE NOT NULL
            )
        """)
        
        # 4. Faculty Table - ADDED user_id for direct link to Users table
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS Faculty (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                name TEXT NOT NULL,
                email TEXT UNIQUE NOT NULL,
                department_id INTEGER,
                user_id INTEGER UNIQUE, -- Link to the Users table
                FOREIGN KEY(department_id) REFERENCES Departments(id),
                FOREIGN KEY(user_id) REFERENCES Users(id)
            )
        """)
        
        # 5. Tasks Table
        cursor.execute("""
            CREATE TABLE IF NOT EXISTS Tasks (
                id INTEGER PRIMARY KEY AUTOINCREMENT,
                description TEXT NOT NULL,
                priority TEXT NOT NULL,
                status TEXT NOT NULL, -- Pending, In Progress, Done
                faculty_id INTEGER,
                FOREIGN KEY(faculty_id) REFERENCES Faculty(id)
            )
        """)
        db.commit()

# Call init_db once when the application starts
init_db()


# --- Utility Functions ---

def is_admin_registered():
    """Checks if any admin user exists in the database."""
    db = get_db()
    cursor = db.cursor()
    cursor.execute("SELECT COUNT(id) FROM Users WHERE role='admin'")
    count = cursor.fetchone()[0]
    return count > 0

def is_setup_complete():
    """Checks if the initial organization setup data exists."""
    db = get_db()
    cursor = db.cursor()
    cursor.execute("SELECT COUNT(id) FROM Organization")
    count = cursor.fetchone()[0]
    return count > 0

# --- Routes and Views ---

@app.route('/', methods=['GET', 'POST'])
def index():
    """Handles Login and Sign Up for all users."""
    message = request.args.get('message', '')
    
    # Check if admin is registered. If not, force signup.
    admin_required = not is_admin_registered()
    
    if admin_required and request.args.get('action') != 'signup' and request.method == 'GET':
        message = "Welcome! The first user must sign up to create the Admin account."
        return render_template('index.html', admin_signup_required=True, message=message)

    if request.method == 'POST':
        action = request.form.get('action')
        email = request.form['email']
        password = request.form['password']
        
        db = get_db()
        cursor = db.cursor()

        if action == 'login':
            cursor.execute("SELECT id, role, password FROM Users WHERE email = ?", (email,))
            user = cursor.fetchone()

            # SECURE: Check password hash
            if user and check_password_hash(user['password'], password): 
                session['user_id'] = user['id']
                session['role'] = user['role']
                
                if user['role'] == 'admin':
                    if not is_setup_complete():
                        return redirect(url_for('setup'))
                    return redirect(url_for('admin_dashboard'))
                
                elif user['role'] == 'faculty':
                    return redirect(url_for('user_dashboard'))
                
            else:
                message = "Login failed. Invalid email or password."

        elif action == 'signup':
            role_to_assign = 'faculty'
            if not is_admin_registered():
                role_to_assign = 'admin' # First user must be admin

            # SECURE: Hash the password before saving
            hashed_password = generate_password_hash(password)
            
            try:
                cursor.execute("INSERT INTO Users (email, password, role) VALUES (?, ?, ?)", 
                               (email, hashed_password, role_to_assign))
                db.commit()
                message = f"Signup successful! You can now log in as {role_to_assign.capitalize()}."
                
                # If the first admin signed up, automatically log them in and redirect to setup
                if role_to_assign == 'admin':
                    user_id = cursor.lastrowid
                    session['user_id'] = user_id
                    session['role'] = 'admin'
                    return redirect(url_for('setup'))
                    
            except sqlite3.IntegrityError:
                message = "This email is already registered. Please log in."
            except Exception as e:
                db.rollback()
                message = f"An unexpected error occurred during signup. Error: {e}"
        
    return render_template('index.html', message=message, admin_signup_required=not is_admin_registered())

@app.route('/logout')
def logout():
    """Clears the user session and redirects to the login page."""
    session.pop('user_id', None)
    session.pop('role', None)
    return redirect(url_for('index', message='You have been successfully logged out.'))

# --- Organization Setup Route ---

@app.route('/setup', methods=['GET', 'POST'])
def setup():
    """Initial setup route for the organization data (Admin only)."""
    if session.get('role') != 'admin':
        return redirect(url_for('index', message="Access denied. Administrator login is required."))

    if is_setup_complete():
        return redirect(url_for('admin_dashboard', message="Organization setup is already complete."))

    message = ""
    if request.method == 'POST':
        org_name = request.form['org_name']
        
        # Ensure conversion to integer for database integrity
        try:
            num_dept = int(request.form['num_dept'])
            num_faculty = int(request.form['num_faculty'])
        except ValueError:
            message = "Number of departments and faculties must be integers."
            return render_template('setup.html', message=message)
        
        db = get_db()
        cursor = db.cursor()
        
        # Insert or update the global organization data (using 1 as PK)
        try:
            cursor.execute("""
                INSERT OR REPLACE INTO Organization (id, org_name, num_departments, num_faculties) 
                VALUES (1, ?, ?, ?)
            """, (org_name, num_dept, num_faculty))
            db.commit()
            message = "Organization setup complete! Redirecting to Admin Dashboard."
            return redirect(url_for('admin_dashboard', message=message))
        except Exception as e:
            message = f"Error during organization setup. Please try again. Error: {e}"
            db.rollback()

    return render_template('setup.html', message=message)


# --- Admin Dashboard Routes ---

@app.route('/admin', methods=['GET', 'POST'])
def admin_dashboard():
    """Admin Dashboard view and handlers for adding data and assigning tasks."""
    if session.get('role') != 'admin':
        return redirect(url_for('index', message="Access denied. Administrator role required."))
    
    if not is_setup_complete():
        return redirect(url_for('setup', message="Please complete the initial organization setup first."))
        
    db = get_db()
    cursor = db.cursor()
    message = request.args.get('message', '')

    # Fetch Data for Display
    organization = cursor.execute("SELECT * FROM Organization WHERE id=1").fetchone()
    departments = cursor.execute("SELECT id, name FROM Departments").fetchall()
    
    # Join Faculty with Department names and count assigned tasks
    faculty_list = cursor.execute("""
        SELECT 
            F.id, F.name, F.email, D.name AS dept_name, 
            COUNT(T.id) AS task_count
        FROM Faculty F
        JOIN Departments D ON F.department_id = D.id
        LEFT JOIN Tasks T ON F.id = T.faculty_id
        GROUP BY F.id
        ORDER BY D.name, F.name
    """).fetchall()

    tasks = cursor.execute("""
        SELECT T.*, F.name AS faculty_name, D.name AS dept_name
        FROM Tasks T
        JOIN Faculty F ON T.faculty_id = F.id
        JOIN Departments D ON F.department_id = D.id
        ORDER BY T.priority
    """).fetchall()
    
    # Handle POST requests from the dashboard (Add Department/Faculty)
    if request.method == 'POST':
        form_type = request.form.get('form_type')
        
        if form_type == 'add_department':
            dept_name = request.form['dept_name']
            try:
                cursor.execute("INSERT INTO Departments (name) VALUES (?)", (dept_name,))
                db.commit()
                message = f"Department '{dept_name}' added successfully."
            except sqlite3.IntegrityError:
                message = f"Department '{dept_name}' already exists. Please choose a different name."
            except Exception as e:
                db.rollback()
                message = f"Error adding department. Error: {e}"

        elif form_type == 'add_faculty':
            fac_name = request.form['fac_name']
            fac_email = request.form['fac_email']
            dept_id = request.form['dept_id']
            # Default password for new faculty (MUST be changed by user!)
            fac_password = generate_password_hash("password") 
            
            try:
                # 1. Add to Users table (role='faculty')
                cursor.execute("INSERT INTO Users (email, password, role) VALUES (?, ?, 'faculty')", 
                               (fac_email, fac_password))
                user_id = cursor.lastrowid # Get the ID of the newly created User
                
                # 2. Add to Faculty table, linking with user_id
                cursor.execute("INSERT INTO Faculty (name, email, department_id, user_id) VALUES (?, ?, ?, ?)", 
                               (fac_name, fac_email, dept_id, user_id))
                db.commit()
                message = f"Faculty member '{fac_name}' added and registered. Default password is 'password'."
            except sqlite3.IntegrityError:
                # If email already exists, it will trigger an error on the Users INSERT or Faculty INSERT
                # We should delete the user if the faculty insert fails, but for simplicity, we rely on UNIQUE constraint
                db.rollback()
                message = f"Faculty member with email '{fac_email}' already exists in Users or Faculty list."
            except Exception as e:
                db.rollback()
                message = f"Error adding faculty member. Error: {e}"
        
        elif form_type == 'assign_task':
            task_desc = request.form['task_desc']
            task_priority = request.form['task_priority']
            faculty_id = request.form['faculty_id']
            
            try:
                cursor.execute("""
                    INSERT INTO Tasks (description, priority, status, faculty_id) 
                    VALUES (?, ?, 'Pending', ?)
                """, (task_desc, task_priority, faculty_id))
                db.commit()
                message = "Task assigned successfully and status set to 'Pending'."
            except Exception as e:
                db.rollback()
                message = f"Error assigning task. Error: {e}"

        return redirect(url_for('admin_dashboard', message=message))

    return render_template('admin_dashboard.html', 
        organization=organization, 
        departments=departments, 
        faculty_list=faculty_list,
        tasks=tasks,
        message=message)


# --- User Dashboard Routes ---

@app.route('/user', methods=['GET', 'POST'])
def user_dashboard():
    """User Dashboard view for viewing and updating tasks."""
    if session.get('role') != 'faculty':
        return redirect(url_for('index', message="Access denied. Faculty role required."))

    db = get_db()
    cursor = db.cursor()
    message = request.args.get('message', '')

    # Get the corresponding faculty_id directly using the user_id from the session
    faculty_row = cursor.execute("SELECT id, name FROM Faculty WHERE user_id = ?", (session['user_id'],)).fetchone()
    
    if not faculty_row:
        message = "Your faculty profile is incomplete. Please contact the administrator."
        # If the user is logged in as faculty but has no faculty profile, log them out.
        return redirect(url_for('logout', message=message))

    faculty_id = faculty_row['id']
    faculty_name = faculty_row['name']

    # Handle POST request to update task status
    if request.method == 'POST':
        task_id = request.form['task_id']
        new_status = request.form['status']
        
        try:
            # Ensure only the currently logged-in faculty member can update their tasks
            cursor.execute("""
                UPDATE Tasks SET status = ? WHERE id = ? AND faculty_id = ?
            """, (new_status, task_id, faculty_id))
            db.commit()
            message = f"Task {task_id} status updated to '{new_status}' successfully."
        except Exception as e:
            db.rollback()
            message = f"Error updating task status. Error: {e}"
        
        return redirect(url_for('user_dashboard', message=message))


    # Fetch all tasks assigned to this faculty member
    tasks = cursor.execute("""
        SELECT id, description, priority, status FROM Tasks 
        WHERE faculty_id = ? 
        ORDER BY 
            CASE priority 
                WHEN 'High' THEN 1 
                WHEN 'Medium' THEN 2 
                WHEN 'Low' THEN 3 
                ELSE 4 
            END, 
            id DESC
    """, (faculty_id,)).fetchall()

    return render_template('user_dashboard.html', 
                            tasks=tasks, 
                            message=message, 
                            faculty_name=faculty_name)

if __name__ == '__main__':
    # Ensure the database is initialized before running
    init_db()
    # It's better practice to use app.config
    app.run(debug=True)