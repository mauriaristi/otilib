// Diagonal semi-sparse scalar rom_eval (table-free, zero dhelpl_t).
// Real deltas: univariate Horner per basis O(k*m).
// Diagonal-OTI deltas: per-basis power chain in diagonal OTI.
// Unity-included from src/c/diagonal.c; file-static prefix: dgsr_.

int dssoti_rom_eval_real(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                         bases_t kb, coeff_t* out){
    coeff_t acc;
    bases_t i = 0, j = 0, kf;
    ord_t act, p;

    if (f == NULL || out == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (kb > 0 && (bases == NULL || deltas == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    acc = f->re;
    kf  = f->nbases;
    act = f->act_order;
    if (kf == 0 || kb == 0 || act == 0){
        *out = acc;
        return OTI_OK;
    }

    /* Two-pointer scan over sorted f->p_bases and bases; univariate Horner per matching basis. */
    while (i < kf && j < kb){
        if (f->p_bases[i] < bases[j]){
            i++;
        } else if (f->p_bases[i] > bases[j]){
            j++;
        } else {
            coeff_t d = deltas[j];
            if (d != 0.0){
                coeff_t h = f->p_im[dssoti_im_index(kf, act, i)];
                for (p = (ord_t)(act - 1u); p >= 1; p--){
                    h = h * d + f->p_im[dssoti_im_index(kf, p, i)];
                }
                acc += d * h;
            }
            i++;
            j++;
        }
    }

    *out = acc;
    return OTI_OK;
}

int dssoti_rom_eval_real_batch(const dssotinum_t* f, const bases_t* bases, const coeff_t* deltas,
                               bases_t kb, uint64_t npts, coeff_t* out){
    uint64_t t;
    bases_t i = 0, j = 0, kf, nmatch = 0;
    bases_t stack_fi[DGSA_STACK_K], stack_di[DGSA_STACK_K];
    bases_t *fi = NULL, *di = NULL;
    size_t maxm;
    ord_t act, p;

    if (f == NULL || out == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (npts == 0){
        return OTI_OK;
    }
    if (kb > 0 && (bases == NULL || deltas == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    kf  = f->nbases;
    act = f->act_order;
    if (kf == 0 || kb == 0 || act == 0){
        for (t = 0; t < npts; t++){ out[t] = f->re; }
        return OTI_OK;
    }

    maxm = (kf < kb) ? (size_t)kf : (size_t)kb;
    fi = (maxm <= DGSA_STACK_K) ? stack_fi : (bases_t*)malloc(maxm * sizeof(bases_t));
    di = (maxm <= DGSA_STACK_K) ? stack_di : (bases_t*)malloc(maxm * sizeof(bases_t));
    if (fi == NULL || di == NULL){
        if (fi != stack_fi) free(fi);
        if (di != stack_di) free(di);
        return OTI_ERR_MEMORY;
    }

    while (i < kf && j < kb){
        if (f->p_bases[i] < bases[j]){
            i++;
        } else if (f->p_bases[i] > bases[j]){
            j++;
        } else {
            fi[nmatch] = i;
            di[nmatch] = j;
            nmatch++;
            i++;
            j++;
        }
    }

    for (t = 0; t < npts; t++){
        const coeff_t* dt = deltas + t * (uint64_t)kb;
        coeff_t acc = f->re;
        bases_t m_idx;
        for (m_idx = 0; m_idx < nmatch; m_idx++){
            coeff_t d = dt[di[m_idx]];
            if (d != 0.0){
                bases_t u = fi[m_idx];
                coeff_t h = f->p_im[dssoti_im_index(kf, act, u)];
                for (p = (ord_t)(act - 1u); p >= 1; p--){
                    h = h * d + f->p_im[dssoti_im_index(kf, p, u)];
                }
                acc += d * h;
            }
        }
        out[t] = acc;
    }

    if (fi != stack_fi) free(fi);
    if (di != stack_di) free(di);
    return OTI_OK;
}

int dssoti_rom_eval_dssoti_to(const dssotinum_t* f, const bases_t* bases,
                              const dssotinum_t* deltas, bases_t kb, dssotinum_t* res){
    bases_t i = 0, j = 0, kf;
    ord_t act, trc_out = 0, p;
    dssotinum_t acc = dssoti_init();
    dssotinum_t pwr = dssoti_init();
    dssotinum_t term = dssoti_init();
    int st = OTI_OK;

    if (f == NULL || res == NULL){
        return OTI_ERR_ARGUMENT;
    }
    if (kb > 0 && (bases == NULL || deltas == NULL)){
        return OTI_ERR_ARGUMENT;
    }

    kf  = f->nbases;
    act = f->act_order;
    for (j = 0; j < kb; j++){
        if (deltas[j].trc_order > trc_out){
            trc_out = deltas[j].trc_order;
        }
    }

    st = dgsm_set_layout(&acc, NULL, 0, trc_out);
    if (st != OTI_OK){ return st; }
    acc.re        = f->re;
    acc.act_order = 0;

    if (kf == 0 || kb == 0 || act == 0){
        st = dssoti_copy_to(&acc, res);
        dssoti_free(&acc);
        return st;
    }

    i = 0; j = 0;
    while (i < kf && j < kb){
        if (f->p_bases[i] < bases[j]){
            i++;
        } else if (f->p_bases[i] > bases[j]){
            j++;
        } else {
            const dssotinum_t* du = &deltas[j];
            coeff_t fp = f->p_im[dssoti_im_index(kf, 1, i)];
            /* Check if any coefficient for this basis is nonzero. */
            int any_nz = (fp != 0.0);
            for (p = 2; p <= act && !any_nz; p++){
                if (f->p_im[dssoti_im_index(kf, p, i)] != 0.0){
                    any_nz = 1;
                }
            }
            if (any_nz){
                st = dssoti_copy_to(du, &pwr);
                if (st == OTI_OK && pwr.trc_order < trc_out){
                    st = dssoti_reserve(&pwr, pwr.nbases, trc_out);
                }
                if (st != OTI_OK){ goto cleanup; }

                if (fp != 0.0){
                    st = dssoti_mul_or_to(&pwr, fp, &term);
                    if (st == OTI_OK){ st = dssoti_sum_oo_to(&acc, &term, &acc); }
                    if (st != OTI_OK){ goto cleanup; }
                }
                for (p = 2; p <= act; p++){
                    st = dgsa_mul_oo_trunc_to(&pwr, du, trc_out, &pwr);
                    if (st != OTI_OK){ goto cleanup; }
                    fp = f->p_im[dssoti_im_index(kf, p, i)];
                    if (fp != 0.0){
                        st = dssoti_mul_or_to(&pwr, fp, &term);
                        if (st == OTI_OK){ st = dssoti_sum_oo_to(&acc, &term, &acc); }
                        if (st != OTI_OK){ goto cleanup; }
                    }
                }
            }
            i++;
            j++;
        }
    }

    st = dssoti_copy_to(&acc, res);
cleanup:
    dssoti_free(&acc);
    dssoti_free(&pwr);
    dssoti_free(&term);
    return st;
}
