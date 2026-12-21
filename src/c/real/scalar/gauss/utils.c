// Real Gauss scalar (fednum_t) dimension checker.

// ****************************************************************************************************
void fednum_dimCheck(fednum_t* num1, fednum_t* num2){

    if (!rfns_same_nip(num1, num2)){

        printf("ERROR: Wrong dimensions in elementwise operation between two fednum arrays.\n");

    }

}
// ----------------------------------------------------------------------------------------------------
