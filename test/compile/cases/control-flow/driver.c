extern int controlflow_if(int control);
extern int controlflow_while(int control);
extern int controlflow_do_while(int control);
extern int controlflow_for(int control);
extern int conditional_expr(int control);
extern float conditional_expr_f(int control);
extern long double conditional_expr_l(int control);
extern int conditional_expr_void(int control);

int main(void) {
    _Bool ok = 1;

    ok &= controlflow_if(1) == 1;
    ok &= controlflow_if(0) == 1;
    ok &= controlflow_if(-1) == 0;
    ok &= controlflow_if(30) == 1;
    ok &= controlflow_if(-30) == 0;

    ok &= controlflow_while(1) == 4;
    ok &= controlflow_while(0) == 3;
    ok &= controlflow_while(5) == 8;

    ok &= controlflow_do_while(1) == 5;
    ok &= controlflow_do_while(0) == 5;
    ok &= controlflow_do_while(5) == 9;

    ok &= controlflow_for(1) == 6;
    ok &= controlflow_for(0) == 5;
    ok &= controlflow_for(5) == 10;

    ok &= conditional_expr(1) == 123;
    ok &= conditional_expr(0) == 456;
    ok &= conditional_expr_f(1) == 234.0f;
    ok &= conditional_expr_f(0) == 567.0f;
    ok &= conditional_expr_l(1) == 345.0l;
    ok &= conditional_expr_l(0) == 678.0l;
    ok &= conditional_expr_void(1) == 456;
    ok &= conditional_expr_void(0) == 789;

    return !ok;
}
