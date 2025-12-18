#include <stdio.h>
#include <stdlib.h>
#include <string.h>
//#include <sqlite3.h>
#include "db.h" // Include SQLite functions

#define MAX_NAME 50
#define MAX_ID 10

// --- Data Structures ---

struct Task {
    char taskName[MAX_NAME];
    int priority; // Lower number = Higher priority
    struct Task *next;
    // Optionally add status: 0 = pending, 1 = done
    // int status;
};

struct TreeNode {
    char name[MAX_NAME];
    char id[MAX_ID];
    char subject[MAX_NAME];
    struct Task *taskHead;
    struct TreeNode *firstChild;
    struct TreeNode *nextSibling;
};

// --- Utility macro ---
#define COPY_STR(dest, src) do { strncpy((dest), (src), sizeof(dest)-1); (dest)[sizeof(dest)-1] = '\0'; } while(0)

// --- Utility Functions ---

struct TreeNode* createNode(const char *name, const char *id, const char *subject) {
    struct TreeNode *newNode = (struct TreeNode*) malloc(sizeof(struct TreeNode));
    if (newNode == NULL) {
        perror("Failed to allocate memory for TreeNode");
        exit(EXIT_FAILURE);
    }
    COPY_STR(newNode->name, name ? name : "");
    COPY_STR(newNode->id, id ? id : "");
    COPY_STR(newNode->subject, subject ? subject : "");
    newNode->taskHead = NULL;
    newNode->firstChild = NULL;
    newNode->nextSibling = NULL;
    return newNode;
}

void addChild(struct TreeNode *parent, struct TreeNode *child) {
    if (!parent || !child) return;
    if (parent->firstChild == NULL) parent->firstChild = child;
    else {
        struct TreeNode *temp = parent->firstChild;
        while (temp->nextSibling != NULL) temp = temp->nextSibling;
        temp->nextSibling = child;
    }
}

struct TreeNode* findNodeByName(struct TreeNode *root, const char *name) {
    if (root == NULL) return NULL;
    if (name && strcmp(root->name, name) == 0) return root;
    struct TreeNode *found = findNodeByName(root->firstChild, name);
    if (found != NULL) return found;
    return findNodeByName(root->nextSibling, name);
}

int totalPriority(struct TreeNode *faculty) {
    if (!faculty) return 0;
    int total = 0;
    struct Task *temp = faculty->taskHead;
    while (temp != NULL) {
        total += temp->priority;
        temp = temp->next;
    }
    return total;
}

void insertTask(struct TreeNode *faculty, const char *taskName, int priority) {
    if (!faculty || !taskName) return;
    struct Task *newTask = (struct Task*) malloc(sizeof(struct Task));
    if (newTask == NULL) { perror("Failed to allocate Task"); return; }
    COPY_STR(newTask->taskName, taskName);
    newTask->priority = priority; newTask->next = NULL;

    if (faculty->taskHead == NULL || priority < faculty->taskHead->priority) {
        newTask->next = faculty->taskHead;
        faculty->taskHead = newTask;
        return;
    }

    struct Task *temp = faculty->taskHead;
    while (temp->next != NULL && temp->next->priority <= priority) temp = temp->next;
    newTask->next = temp->next;
    temp->next = newTask;
}

struct TreeNode* findBestFaculty(struct TreeNode *root) {
    if (root == NULL) return NULL;
    struct TreeNode *bestFaculty = NULL;
    int minPriority = -1;

    // If node has an ID it is a faculty (leaf)
    if (strlen(root->id) > 0) {
        bestFaculty = root;
        minPriority = totalPriority(root);
    }

    struct TreeNode *candidateFromChild = findBestFaculty(root->firstChild);
    if (candidateFromChild != NULL) {
        int candidatePriority = totalPriority(candidateFromChild);
        if (bestFaculty == NULL || candidatePriority < minPriority) {
            bestFaculty = candidateFromChild;
            minPriority = candidatePriority;
        }
    }

    struct TreeNode *candidateFromSibling = findBestFaculty(root->nextSibling);
    if (candidateFromSibling != NULL) {
        int candidatePriority = totalPriority(candidateFromSibling);
        if (bestFaculty == NULL || candidatePriority < minPriority) {
            bestFaculty = candidateFromSibling;
            minPriority = candidatePriority; // <--- fixed: update minPriority
        }
    }
    return bestFaculty;
}

void displayHierarchy(struct TreeNode *root, int level) {
    if (root == NULL) return;
    for (int i = 0; i < level; i++) printf("   ");
    if (strlen(root->id) == 0) {
        printf("[ORG/DEPT]: %s\n", root->name);
    } else {
        printf("[FACULTY]: %s (ID: %s, Subject: %s) [Workload: %d]\n",
               root->name, root->id, root->subject, totalPriority(root));
        struct Task *temp = root->taskHead;
        if (temp != NULL) {
            for (int i = 0; i < level; i++) printf("   ");
            printf("  Tasks:\n");
        }
        while (temp != NULL) {
            for (int i = 0; i < level; i++) printf("   ");
            printf("   Task: %s [Priority: %d]\n", temp->taskName, temp->priority);
            temp = temp->next;
        }
    }
    displayHierarchy(root->firstChild, level + 1);
    displayHierarchy(root->nextSibling, level);
}

struct TreeNode* buildOrganization() {
    char orgName[MAX_NAME];
    printf("--- Setup: Organization Hierarchy ---\n");
    printf("Enter Organization Name (Root): "); scanf(" %[^\n]", orgName);

    struct TreeNode *root = createNode(orgName, "", "");
    if (!addDeptToDB(orgName, "")) {
        fprintf(stderr, "Warning: Failed to add root org to DB\n");
    }

    int deptCount;
    printf("Enter number of Departments: ");
    while (scanf("%d", &deptCount) != 1) { while (getchar() != '\n'); printf("Enter number of Departments: "); }
    for (int i = 0; i < deptCount; i++) {
        char deptName[MAX_NAME];
        printf("\nEnter Department %d Name: ", i+1); scanf(" %[^\n]", deptName);

        struct TreeNode *deptNode = createNode(deptName, "", "");
        addChild(root, deptNode);
        if (!addDeptToDB(deptName, orgName)) fprintf(stderr, "Warning: addDeptToDB failed for %s\n", deptName);

        int facultyCount;
        printf("How many Faculty members in %s: ", deptName);
        while (scanf("%d", &facultyCount) != 1) { while (getchar() != '\n'); printf("How many Faculty members in %s: ", deptName); }
        for (int j = 0; j < facultyCount; j++) {
            char fID[MAX_ID], fName[MAX_NAME], fSubject[MAX_NAME];
            printf("Enter Faculty %d details:\n", j+1);
            printf("  ID : "); scanf(" %9s", fID);
            printf("  Name: "); scanf(" %[^\n]", fName);
            printf("  Subject/Specialty: "); scanf(" %[^\n]", fSubject);

            struct TreeNode *facultyNode = createNode(fName, fID, fSubject);
            addChild(deptNode, facultyNode);
            if (!addFacultyToDB(fID, fName, fSubject, deptName)) fprintf(stderr, "Warning: addFacultyToDB failed for %s\n", fName);
        }
    }
    return root;
}

void assignTask(struct TreeNode *root) {
    char tName[MAX_NAME];
    int priority;
    printf("\n--- Task Assignment ---\nEnter Task Name: "); scanf(" %[^\n]", tName);
    printf("Enter Task Priority (1-10): "); while (scanf("%d",&priority) != 1) { while (getchar() != '\n'); printf("Enter Task Priority (1-10): ");}

    struct TreeNode *bestFaculty = findBestFaculty(root);
    if (bestFaculty != NULL) {
        insertTask(bestFaculty, tName, priority);
        if (!addTaskToDB(tName, priority, bestFaculty->id)) {
            fprintf(stderr, "Warning: addTaskToDB failed for task '%s'\n", tName);
        }
        printf("\n  Task '%s' (P:%d) assigned to Faculty %s (ID: %s)\n",
               tName, priority, bestFaculty->name, bestFaculty->id);
    } else {
        printf("No faculty found to assign task.\n");
    }
}

void addNode(struct TreeNode *root) {
    int choice;
    printf("\n--- Add Node ---\n1. Department\n2. Faculty\nChoice: ");
    while (scanf("%d", &choice) != 1) { while (getchar() != '\n'); printf("Choice: "); }

    char parentName[MAX_NAME], newNodeName[MAX_NAME], id[MAX_ID], subject[MAX_NAME];
    if (choice == 1) {
        printf("Enter Org/Dept Name to attach: "); scanf(" %[^\n]", parentName);
        struct TreeNode *parent = findNodeByName(root, parentName);
        if (!parent) { printf("Parent not found!\n"); return; }
        printf("Enter new Department Name: "); scanf(" %[^\n]", newNodeName);
        struct TreeNode *deptNode = createNode(newNodeName, "", "");
        addChild(parent, deptNode);
        if (!addDeptToDB(newNodeName, parentName)) fprintf(stderr, "Warning: addDeptToDB failed\n");
        printf(" Department '%s' added under '%s'\n", newNodeName, parentName);
    } else if (choice == 2) {
        printf("Enter Department Name to attach Faculty: "); scanf(" %[^\n]", parentName);
        struct TreeNode *parent = findNodeByName(root, parentName);
        if (!parent) { printf("Parent not found!\n"); return; }
        printf("Enter Faculty ID: "); scanf(" %9s", id);
        printf("Enter Faculty Name: "); scanf(" %[^\n]", newNodeName);
        printf("Enter Faculty Subject: "); scanf(" %[^\n]", subject);
        struct TreeNode *facultyNode = createNode(newNodeName, id, subject);
        addChild(parent, facultyNode);
        if (!addFacultyToDB(id, newNodeName, subject, parentName)) fprintf(stderr, "Warning: addFacultyToDB failed\n");
        printf(" Faculty '%s' added under Department '%s'\n", newNodeName, parentName);
    } else {
        printf(" Invalid choice!\n");
    }
}

void deleteTask(struct TreeNode *root) {
    char facultyName[MAX_NAME], taskName[MAX_NAME];
    printf("\n--- Delete Task ---\nFaculty Name: "); scanf(" %[^\n]", facultyName);
    printf("Task Name to delete: "); scanf(" %[^\n]", taskName);

    struct TreeNode *faculty = findNodeByName(root, facultyName);
    if (!faculty || strlen(faculty->id) == 0) { printf("Faculty not found.\n"); return; }
    struct Task *temp = faculty->taskHead, *prev = NULL;
    while (temp != NULL) {
        if (strcmp(temp->taskName, taskName) == 0) {
            if (prev == NULL) faculty->taskHead = temp->next; else prev->next = temp->next;
            free(temp);
            if (!deleteTaskFromDB(taskName, faculty->id)) fprintf(stderr, "Warning: deleteTaskFromDB failed\n");
            printf(" Task '%s' deleted from Faculty '%s'.\n", taskName, facultyName);
            return;
        }
        prev = temp; temp = temp->next;
    }
    printf(" Task '%s' not found for Faculty '%s'.\n", taskName, facultyName);
}

void freeTasks(struct Task *head) {
    struct Task *cur = head, *next;
    while (cur) { next = cur->next; free(cur); cur = next; }
}

void freeTree(struct TreeNode *root) {
    if (!root) return;
    freeTree(root->firstChild);
    freeTree(root->nextSibling);
    freeTasks(root->taskHead);
    free(root);
}

int main() {
    const char *dbfile = "organization.db";
    if (!initDatabase(dbfile)) {
        fprintf(stderr, "Failed to initialize database '%s'. Exiting.\n", dbfile);
        return EXIT_FAILURE;
    }

    struct TreeNode *organizationRoot = NULL;
    int choice;

    organizationRoot = buildOrganization();

    do {
        printf("\n\n=============== WORKLOAD MANAGER MENU ===============\n");
        printf("1. Assign New Task\n2. Delete Task\n3. Add Department/Faculty\n4. Display Hierarchy\n5. Exit\nChoice: ");
        if (scanf("%d", &choice) != 1) { choice = 0; while (getchar() != '\n'); }

        switch (choice) {
            case 1: assignTask(organizationRoot); break;
            case 2: deleteTask(organizationRoot); break;
            case 3: addNode(organizationRoot); break;
            case 4: printf("\n--- Organization Workload ---\n"); displayHierarchy(organizationRoot, 0); break;
            case 5: printf("\nExiting... Freeing memory.\n"); break;
            default: printf("Invalid choice. Enter 1-5.\n");
        }
    } while (choice != 5);

    if (organizationRoot) freeTree(organizationRoot);
    return 0;
}
