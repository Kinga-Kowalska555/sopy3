void kick_student(studentsList_t *studentsList)
{
    if (studentsList->present == 0)
        return;

    int index = rand() % studentsList->present;

    int curIndex = 0;

    for (int i = 0; i < studentsList->count; i++)
    {
        if (studentsList->removed[i] == false)
        {
            if (curIndex == index)
            {
                HANDLE_ERR(pthread_cancel(
                    studentsList->thStudents[i]));

                studentsList->removed[i] = true;

                studentsList->present--;

                break;
            }

            curIndex++;
        }
    }
}
